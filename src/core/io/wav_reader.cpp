#include "core/io/audio_io.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <limits>
#include <new>
#include <utility>

namespace audio_toolkit {
namespace {

std::uint16_t read_u16(const unsigned char* bytes) noexcept {
    return static_cast<std::uint16_t>(bytes[0] | (std::uint16_t(bytes[1]) << 8));
}

std::uint32_t read_u32(const unsigned char* bytes) noexcept {
    return std::uint32_t(bytes[0]) | (std::uint32_t(bytes[1]) << 8) |
        (std::uint32_t(bytes[2]) << 16) | (std::uint32_t(bytes[3]) << 24);
}

bool read_exact(std::ifstream& input, unsigned char* bytes, std::size_t count) {
    return static_cast<bool>(input.read(reinterpret_cast<char*>(bytes),
        static_cast<std::streamsize>(count)));
}

struct WavInfo {
    std::uint32_t sample_rate_hz = 0;
    std::uint16_t channels = 0;
    std::uint64_t frames = 0;
};

// Validate the declared RIFF boundaries and supported PCM encoding before
// handing the file to miniaudio. Never use the file extension as evidence.
Status inspect_wav(const std::filesystem::path& path, WavInfo& info) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        return Status::IoError;
    }
    const auto end = input.tellg();
    if (end < 0) {
        return Status::IoError;
    }
    const std::uint64_t file_bytes = static_cast<std::uint64_t>(end);
    if (file_bytes < 12) {
        return Status::InvalidArgument;
    }
    input.seekg(0);
    std::array<unsigned char, 12> header{};
    if (!read_exact(input, header.data(), header.size())) {
        return Status::IoError;
    }
    if (!std::equal(header.begin(), header.begin() + 4, "RIFF") ||
        !std::equal(header.begin() + 8, header.end(), "WAVE")) {
        return Status::InvalidArgument;
    }
    // The RIFF size is limited to 32 bits. An incomplete container is not
    // usable even if a decoder would silently return a shorter final block.
    const std::uint64_t riff_end = std::uint64_t(read_u32(header.data() + 4)) + 8;
    if (riff_end != file_bytes) {
        return Status::InvalidArgument;
    }

    bool found_format = false;
    bool found_data = false;
    std::uint16_t block_align = 0;
    std::uint32_t data_bytes = 0;
    std::uint64_t offset = 12;
    while (offset < riff_end) {
        if (riff_end - offset < 8) {
            return Status::InvalidArgument;
        }
        std::array<unsigned char, 8> chunk{};
        if (!read_exact(input, chunk.data(), chunk.size())) {
            return Status::IoError;
        }
        offset += 8;
        const std::uint32_t size = read_u32(chunk.data() + 4);
        const std::uint64_t padded_size = std::uint64_t(size) + (size & 1u);
        if (padded_size > riff_end - offset) {
            return Status::InvalidArgument;
        }

        if (std::equal(chunk.begin(), chunk.begin() + 4, "fmt ")) {
            if (found_format || size < 16) {
                return Status::InvalidArgument;
            }
            std::array<unsigned char, 16> fields{};
            if (!read_exact(input, fields.data(), fields.size())) {
                return Status::IoError;
            }
            const std::uint16_t encoding = read_u16(fields.data());
            info.channels = read_u16(fields.data() + 2);
            info.sample_rate_hz = read_u32(fields.data() + 4);
            const std::uint32_t byte_rate = read_u32(fields.data() + 8);
            block_align = read_u16(fields.data() + 12);
            const std::uint16_t bits = read_u16(fields.data() + 14);
            if (encoding != 1 && encoding != 3) {
                return Status::UnsupportedFormat;
            }
            if ((encoding == 1 && bits != 8 && bits != 16 && bits != 24 && bits != 32) ||
                (encoding == 3 && bits != 32)) {
                return Status::UnsupportedFormat;
            }
            if (info.channels == 0 || info.channels > 8 || info.sample_rate_hz == 0 ||
                block_align != info.channels * (bits / 8) ||
                std::uint64_t(info.sample_rate_hz) * block_align != byte_rate) {
                return Status::InvalidArgument;
            }
            found_format = true;
        } else if (std::equal(chunk.begin(), chunk.begin() + 4, "data")) {
            if (found_data) {
                return Status::InvalidArgument;
            }
            data_bytes = size;
            found_data = true;
        }

        offset += padded_size;
        input.seekg(static_cast<std::streamoff>(offset));
        if (!input) {
            return Status::IoError;
        }
    }
    if (!found_format || !found_data || data_bytes % block_align != 0) {
        return Status::InvalidArgument;
    }
    info.frames = data_bytes / block_align;
    return Status::Ok;
}

class WavSource final : public AudioSource {
public:
    WavSource(std::unique_ptr<AudioSource> decoder, std::uint64_t frames) noexcept
        : decoder_(std::move(decoder)), total_(frames), remaining_(frames) {}

    const AudioFormat& format() const noexcept override { return decoder_->format(); }
    std::optional<std::uint64_t> total_frames() const noexcept override { return total_; }

    AudioBufferResult read(std::size_t max_frames) noexcept override {
        if (closed_ || max_frames == 0) {
            return {Status::InvalidArgument, std::nullopt};
        }
        if (remaining_ == 0) {
            return {Status::EndOfStream, std::nullopt};
        }
        const auto count = static_cast<std::size_t>(
            std::min<std::uint64_t>(max_frames, remaining_));
        auto result = decoder_->read(count);
        if (result.status == Status::EndOfStream ||
            (result.status == Status::Ok && (!result.buffer ||
                result.buffer->frame_count() == 0))) {
            (void)close();
            return {Status::IoError, std::nullopt};
        }
        if (result.status != Status::Ok) {
            (void)close();
            return result;
        }
        const std::size_t read = result.buffer->frame_count();
        if (read > count) {
            (void)close();
            return {Status::InternalError, std::nullopt};
        }
        if (read < count) {
            (void)close();
            return {Status::IoError, std::nullopt};
        }
        remaining_ -= read;
        return result;
    }

    Status close() noexcept override {
        if (std::exchange(closed_, true)) {
            return Status::Ok;
        }
        return decoder_->close();
    }

private:
    std::unique_ptr<AudioSource> decoder_;
    std::uint64_t total_;
    std::uint64_t remaining_;
    bool closed_ = false;
};

}

AudioSourceResult open_wav_decoder(const std::filesystem::path& path) noexcept {
    const auto& native_path = path.native();
    if (native_path.empty() ||
        native_path.find(std::filesystem::path::value_type{}) !=
            std::filesystem::path::string_type::npos) {
        return {Status::InvalidArgument, nullptr};
    }
    try {
        WavInfo info;
        const Status status = inspect_wav(path, info);
        if (status != Status::Ok) {
            return {status, nullptr};
        }
        auto decoder = open_audio_decoder(path);
        if (decoder.status != Status::Ok) {
            return decoder;
        }
        const auto& format = decoder.source->format();
        if (format.sample_rate_hz != info.sample_rate_hz ||
            format.channel_count != info.channels ||
            format.representation != SampleRepresentation::Float32) {
            return {Status::UnsupportedFormat, nullptr};
        }
        return {Status::Ok, std::make_unique<WavSource>(std::move(decoder.source), info.frames)};
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, nullptr};
    } catch (...) {
        return {Status::IoError, nullptr};
    }
}

}
