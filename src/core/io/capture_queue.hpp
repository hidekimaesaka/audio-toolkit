#ifndef AUDIO_TOOLKIT_CORE_IO_CAPTURE_QUEUE_HPP
#define AUDIO_TOOLKIT_CORE_IO_CAPTURE_QUEUE_HPP

#include "core/audio_buffer.hpp"

#include <condition_variable>
#include <mutex>
#include <vector>

namespace audio_toolkit::detail {

// Bounded interleaved Float32 ring. The callback borrows samples only for
// push(); read returns independently owned buffers. A terminal error discards
// queued data rather than silently presenting a discontinuous stream.
class CaptureQueue {
public:
    CaptureQueue(AudioFormat format, std::size_t capacity_frames);
    void push(const float* samples, std::size_t frames) noexcept;
    void finish(Status status) noexcept;
    [[nodiscard]] AudioBufferResult read(std::size_t max_frames) noexcept;
    [[nodiscard]] const AudioFormat& format() const noexcept { return format_; }

private:
    AudioFormat format_;
    std::vector<float> samples_;
    std::size_t capacity_;
    std::size_t head_ = 0;
    std::size_t size_ = 0;
    Status terminal_ = Status::Ok;
    std::mutex mutex_;
    std::condition_variable ready_;
};

}

#endif
