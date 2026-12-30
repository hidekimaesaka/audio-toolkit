#include "core/io/audio_io.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <limits>
#include <new>
#include <utility>

namespace audio_toolkit {
namespace {

void put_u16(unsigned char* bytes, std::uint16_t value) noexcept {
    bytes[0] = static_cast<unsigned char>(value);
    bytes[1] = static_cast<unsigned char>(value >> 8);
}

void put_u32(unsigned char* bytes, std::uint32_t value) noexcept {
    for (unsigned i = 0; i < 4; ++i) {
        bytes[i] = static_cast<unsigned char>(value >> (8 * i));
    }
}

class WavEncoder final : public AudioEncoder {
public:
    explicit WavEncoder(AudioFormat format) : format_(std::move(format)) {}

    Status open(const std::filesystem::path& path) {
        output_.open(path, std::ios::binary | std::ios::trunc);
        if (!output_) {
            return Status::IoError;
        }
        std::array<unsigned char, 56> header{};
        const unsigned char riff[] = {'R', 'I', 'F', 'F'};
        const unsigned char wave_fmt[] = {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '};
        const unsigned char fact[] = {'f', 'a', 'c', 't'};
        const unsigned char data[] = {'d', 'a', 't', 'a'};
        for (unsigned i = 0; i < 4; ++i) {
            header[i] = riff[i];
            header[36 + i] = fact[i];
            header[48 + i] = data[i];
        }
        for (unsigned i = 0; i < 8; ++i) {
            header[8 + i] = wave_fmt[i];
        }
        put_u32(header.data() + 16, 16);
        put_u16(header.data() + 20, 3);
        put_u16(header.data() + 22, static_cast<std::uint16_t>(format_.channel_count));
        put_u32(header.data() + 24, format_.sample_rate_hz);
        const auto alignment = static_cast<std::uint16_t>(format_.channel_count * 4);
        put_u32(header.data() + 28, format_.sample_rate_hz * alignment);
        put_u16(header.data() + 32, alignment);
        put_u16(header.data() + 34, 32);
        put_u32(header.data() + 40, 4);
        output_.write(reinterpret_cast<const char*>(header.data()), header.size());
        return output_ ? Status::Ok : Status::IoError;
    }

    Status write(AudioBufferView block) noexcept override {
        if (terminal_) {
            return Status::InvalidArgument;
        }
        const auto& format = block.format();
        if (format.sample_rate_hz != format_.sample_rate_hz ||
            format.channel_count != format_.channel_count ||
            format.representation != format_.representation ||
            format.channel_map != format_.channel_map ||
            block.layout() != BufferLayout::Interleaved) {
            return fail(Status::InvalidArgument);
        }
        const std::uint64_t frame_bytes = std::uint64_t(format_.channel_count) * 4;
        const std::uint64_t limit = std::numeric_limits<std::uint32_t>::max() - 48u;
        if (block.frame_count() > (limit - data_bytes_) / frame_bytes) {
            return fail(Status::UnsupportedFormat);
        }
        if (block.frame_count() == 0) {
            return Status::Ok;
        }
        const float* samples = block.channel_data<float>(0);
        if (!samples) {
            return fail(Status::InvalidArgument);
        }
        std::array<unsigned char, 4096> bytes{};
        std::size_t used = 0;
        for (std::size_t frame = 0; frame < block.frame_count(); ++frame) {
            for (std::size_t channel = 0; channel < format_.channel_count; ++channel) {
                const float sample = samples[frame * block.frame_stride() + channel];
                put_u32(bytes.data() + used, std::bit_cast<std::uint32_t>(sample));
                used += 4;
                if (used == bytes.size()) {
                    output_.write(reinterpret_cast<const char*>(bytes.data()), used);
                    used = 0;
                }
            }
        }
        if (used != 0) {
            output_.write(reinterpret_cast<const char*>(bytes.data()), used);
        }
        if (!output_) {
            return fail(Status::IoError);
        }
        data_bytes_ += std::uint64_t(block.frame_count()) * frame_bytes;
        return Status::Ok;
    }

    Status close() noexcept override {
        if (terminal_) {
            return close_status_;
        }
        terminal_ = true;
        std::array<unsigned char, 4> bytes{};
        put_u32(bytes.data(), static_cast<std::uint32_t>(48 + data_bytes_));
        output_.seekp(4);
        output_.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        put_u32(bytes.data(), static_cast<std::uint32_t>(
            data_bytes_ / (std::uint64_t(format_.channel_count) * 4)));
        output_.seekp(44);
        output_.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        put_u32(bytes.data(), static_cast<std::uint32_t>(data_bytes_));
        output_.seekp(52);
        output_.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        output_.flush();
        const bool success = static_cast<bool>(output_);
        output_.close();
        close_status_ = success && !output_.fail() ? Status::Ok : Status::IoError;
        return close_status_;
    }

private:
    Status fail(Status status) noexcept {
        terminal_ = true;
        close_status_ = status;
        output_.close();
        return status;
    }

    AudioFormat format_;
    std::ofstream output_;
    std::uint64_t data_bytes_ = 0;
    bool terminal_ = false;
    Status close_status_ = Status::InvalidArgument;
};

}

AudioEncoderResult open_wav_encoder(
    const std::filesystem::path& path, const AudioFormat& format) noexcept {
    const auto& native_path = path.native();
    if (native_path.empty() ||
        native_path.find(std::filesystem::path::value_type{}) !=
            std::filesystem::path::string_type::npos) {
        return {Status::InvalidArgument, nullptr};
    }
    const Status validation = format.validate();
    if (validation != Status::Ok) {
        return {validation, nullptr};
    }
    if (format.representation != SampleRepresentation::Float32 ||
        format.channel_count > 8 || format.channel_map ||
        std::uint64_t(format.sample_rate_hz) * format.channel_count * 4 >
            std::numeric_limits<std::uint32_t>::max()) {
        return {Status::UnsupportedFormat, nullptr};
    }
    try {
        auto encoder = std::make_unique<WavEncoder>(format);
        const Status status = encoder->open(path);
        if (status != Status::Ok) {
            return {status, nullptr};
        }
        return {Status::Ok, std::move(encoder)};
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, nullptr};
    } catch (...) {
        return {Status::IoError, nullptr};
    }
}

}
