#ifndef AUDIO_TOOLKIT_CORE_IO_CAPTURE_SOURCE_HPP
#define AUDIO_TOOLKIT_CORE_IO_CAPTURE_SOURCE_HPP

#include "core/io/audio_io.hpp"
#include "core/io/capture_queue.hpp"

namespace audio_toolkit::detail {

// Private seam: a backend must stop/join every callback before stop returns.
// start may publish callbacks until stop, including when start reports failure.
class CaptureBackend {
public:
    virtual ~CaptureBackend() = default;
    [[nodiscard]] virtual const AudioFormat& format() const noexcept = 0;
    [[nodiscard]] virtual Status start(CaptureQueue& queue) noexcept = 0;
    virtual void stop() noexcept = 0;
};

[[nodiscard]] AudioSourceResult make_capture_source(
    std::unique_ptr<CaptureBackend> backend, std::size_t queue_frames) noexcept;

}

#endif
