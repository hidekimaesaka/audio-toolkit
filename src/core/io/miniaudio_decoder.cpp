#include "core/io/audio_io.hpp"

#include <new>
#include <optional>
#include <utility>

#include <miniaudio.h>

namespace audio_toolkit {
namespace {

Status to_status(ma_result result) noexcept {
    switch (result) {
    case MA_SUCCESS:
        return Status::Ok;
    case MA_INVALID_ARGS:
    case MA_INVALID_DATA:
    case MA_INVALID_FILE:
    case MA_OUT_OF_RANGE:
        return Status::InvalidArgument;
    case MA_FORMAT_NOT_SUPPORTED:
    case MA_NO_BACKEND:
    case MA_NOT_IMPLEMENTED:
        return Status::UnsupportedFormat;
    case MA_OUT_OF_MEMORY:
    case MA_TOO_MANY_OPEN_FILES:
        return Status::ResourceExhausted;
    case MA_ACCESS_DENIED:
    case MA_DOES_NOT_EXIST:
    case MA_PATH_TOO_LONG:
    case MA_NAME_TOO_LONG:
    case MA_NOT_DIRECTORY:
    case MA_IS_DIRECTORY:
    case MA_IO_ERROR:
    case MA_BAD_SEEK:
        return Status::IoError;
    case MA_AT_END:
        return Status::EndOfStream;
    default:
        return Status::InternalError;
    }
}

class MiniaudioDecoder final : public AudioSource {
public:
    ~MiniaudioDecoder() override {
        (void)close();
    }

    [[nodiscard]] Status open(const std::filesystem::path& path) noexcept {
        const ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);
#ifdef _WIN32
        const ma_result result = ma_decoder_init_vfs_w(nullptr, path.c_str(), &config, &decoder_);
#else
        const ma_result result = ma_decoder_init_vfs(nullptr, path.c_str(), &config, &decoder_);
#endif
        if (result != MA_SUCCESS) {
            return to_status(result);
        }
        open_ = true;

        ma_format representation = ma_format_unknown;
        ma_uint32 channels = 0;
        ma_uint32 sample_rate = 0;
        const ma_result metadata = ma_decoder_get_data_format(
            &decoder_, &representation, &channels, &sample_rate, nullptr, 0);
        if (metadata != MA_SUCCESS) {
            return to_status(metadata);
        }
        if (representation != ma_format_f32) {
            return Status::UnsupportedFormat;
        }

        format_.sample_rate_hz = sample_rate;
        format_.channel_count = channels;
        format_.representation = SampleRepresentation::Float32;
        return format_.validate();
    }

    const AudioFormat& format() const noexcept override {
        return format_;
    }

    AudioBufferResult read(std::size_t max_frames) noexcept override {
        if (!open_ || max_frames == 0 || !std::in_range<ma_uint64>(max_frames)) {
            return {Status::InvalidArgument, std::nullopt};
        }
        if (at_end_) {
            return {Status::EndOfStream, std::nullopt};
        }

        auto block = AudioBuffer::create(format_, BufferLayout::Interleaved, 0, max_frames);
        if (block.status != Status::Ok) {
            return block;
        }

        ma_uint64 frames_read = 0;
        const ma_result result = ma_decoder_read_pcm_frames(&decoder_,
            block.buffer->mutable_view().channel_data<float>(0), max_frames, &frames_read);
        if (result != MA_SUCCESS && result != MA_AT_END) {
            (void)close();
            return {to_status(result), std::nullopt};
        }
        at_end_ = result == MA_AT_END || frames_read == 0;
        if (frames_read == 0) {
            return {Status::EndOfStream, std::nullopt};
        }
        if (frames_read > max_frames ||
            block.buffer->set_frame_count(static_cast<std::size_t>(frames_read)) != Status::Ok) {
            (void)close();
            return {Status::InternalError, std::nullopt};
        }

        return block;
    }

    Status close() noexcept override {
        if (!std::exchange(open_, false)) {
            return Status::Ok;
        }
        return to_status(ma_decoder_uninit(&decoder_));
    }

private:
    ma_decoder decoder_{};
    AudioFormat format_;
    bool open_ = false;
    bool at_end_ = false;
};

}

AudioSourceResult open_audio_decoder(const std::filesystem::path& path) noexcept {
    const auto& native_path = path.native();
    if (native_path.empty() ||
        native_path.find(std::filesystem::path::value_type{}) != std::filesystem::path::string_type::npos) {
        return {Status::InvalidArgument, nullptr};
    }

    try {
        auto decoder = std::make_unique<MiniaudioDecoder>();
        const Status status = decoder->open(path);
        if (status != Status::Ok) {
            return {status, nullptr};
        }
        return {Status::Ok, std::move(decoder)};
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, nullptr};
    }
}

}
