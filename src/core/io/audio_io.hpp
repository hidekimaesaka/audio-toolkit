#ifndef AUDIO_TOOLKIT_CORE_IO_AUDIO_IO_HPP
#define AUDIO_TOOLKIT_CORE_IO_AUDIO_IO_HPP

#include "core/audio_buffer.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <cstdint>

namespace audio_toolkit {

// A pull-based decoded source. File decoders and future capture adapters
// share this interface; it does not specify real-time or concurrent access.
class AudioSource {
public:
    virtual ~AudioSource() = default;

    [[nodiscard]] virtual const AudioFormat& format() const noexcept = 0;
    // Absent for streams with an unknown total; zero denotes a known empty file.
    [[nodiscard]] virtual std::optional<std::uint64_t> total_frames() const noexcept {
        return std::nullopt;
    }
    // On success returns a non-empty block of at most max_frames. An
    // exhausted source returns EndOfStream with no block.
    [[nodiscard]] virtual AudioBufferResult read(std::size_t max_frames) noexcept = 0;
    [[nodiscard]] virtual Status close() noexcept = 0;

protected:
    AudioSource() = default;
    AudioSource(const AudioSource&) = delete;
    AudioSource& operator=(const AudioSource&) = delete;
};

// The block is borrowed only during write. close() finalizes successful
// output. Destruction without close() releases resources without declaring
// success; callers must discard any resulting partial destination.
class AudioEncoder {
public:
    virtual ~AudioEncoder() = default;

    [[nodiscard]] virtual Status write(AudioBufferView block) noexcept = 0;
    [[nodiscard]] virtual Status close() noexcept = 0;

protected:
    AudioEncoder() = default;
    AudioEncoder(const AudioEncoder&) = delete;
    AudioEncoder& operator=(const AudioEncoder&) = delete;
};

struct AudioSourceResult {
    Status status;
    std::unique_ptr<AudioSource> source;
};

struct AudioEncoderResult {
    Status status;
    std::unique_ptr<AudioEncoder> encoder;
};

// Opens a file decoder that produces interleaved Float32 at the source's
// sample rate and channel count. No speaker map is inferred.
[[nodiscard]] AudioSourceResult open_audio_decoder(const std::filesystem::path& path) noexcept;

// Accepts RIFF/WAVE PCM (8/16/24/32-bit) and IEEE float (32-bit), up to
// eight channels, converted to interleaved Float32 without resampling.
// Rejects malformed or truncated files before publishing a source.
[[nodiscard]] AudioSourceResult open_wav_decoder(const std::filesystem::path& path) noexcept;

// Opens a RIFF/WAVE IEEE Float32 sink. Only interleaved buffers with an
// absent channel map and one to eight channels are accepted. close() must
// succeed for the destination to be considered complete.
[[nodiscard]] AudioEncoderResult open_wav_encoder(
    const std::filesystem::path& path, const AudioFormat& format) noexcept;

}

#endif
