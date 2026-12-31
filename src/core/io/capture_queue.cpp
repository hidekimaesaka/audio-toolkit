#include "core/io/capture_queue.hpp"

#include <algorithm>
#include <utility>

namespace audio_toolkit::detail {

CaptureQueue::CaptureQueue(AudioFormat format, std::size_t capacity_frames)
    : format_(std::move(format)), samples_(capacity_frames * format_.channel_count),
      capacity_(capacity_frames) {}

void CaptureQueue::push(const float* samples, std::size_t frames) noexcept {
    std::lock_guard lock(mutex_);
    if (terminal_ != Status::Ok || frames == 0) return;
    if (!samples || frames > capacity_ - size_) {
        terminal_ = samples ? Status::ResourceExhausted : Status::IoError;
        size_ = 0;
        ready_.notify_all();
        return;
    }
    const std::size_t channels = format_.channel_count;
    for (std::size_t f = 0; f < frames; ++f) {
        const std::size_t index = (head_ + size_ + f) % capacity_;
        std::copy_n(samples + f * channels, channels, samples_.data() + index * channels);
    }
    size_ += frames;
    ready_.notify_one();
}

void CaptureQueue::finish(Status status) noexcept {
    std::lock_guard lock(mutex_);
    if (terminal_ == Status::Ok) terminal_ = status;
    size_ = 0;
    ready_.notify_all();
}

AudioBufferResult CaptureQueue::read(std::size_t max_frames) noexcept {
    if (max_frames == 0) return {Status::InvalidArgument, std::nullopt};
    const std::size_t limit = std::min(max_frames, capacity_);
    auto block = AudioBuffer::create(format_, BufferLayout::Interleaved, 0, limit);
    if (block.status != Status::Ok) return block;
    std::unique_lock lock(mutex_);
    ready_.wait(lock, [&] { return terminal_ != Status::Ok || size_ != 0; });
    if (terminal_ != Status::Ok) return {terminal_, std::nullopt};
    const std::size_t frames = std::min(size_, limit);
    const auto channels = format_.channel_count;
    float* out = block.buffer->mutable_view().channel_data<float>(0);
    for (std::size_t f = 0; f < frames; ++f) {
        const std::size_t index = (head_ + f) % capacity_;
        std::copy_n(samples_.data() + index * channels, channels, out + f * channels);
    }
    head_ = (head_ + frames) % capacity_;
    size_ -= frames;
    lock.unlock();
    if (block.buffer->set_frame_count(frames) != Status::Ok) {
        return {Status::InternalError, std::nullopt};
    }
    return block;
}

}
