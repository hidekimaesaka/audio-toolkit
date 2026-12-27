#include "core/audio_buffer.hpp"

#include <limits>
#include <new>

namespace audio_toolkit {

AudioBuffer::AudioBuffer(AudioBuffer&& other) noexcept {
    swap(other);
}

AudioBuffer& AudioBuffer::operator=(AudioBuffer&& other) noexcept {
    AudioBuffer moved(std::move(other));
    swap(moved);
    return *this;
}

void AudioBuffer::swap(AudioBuffer& other) noexcept {
    using std::swap;
    swap(format_, other.format_);
    swap(layout_, other.layout_);
    swap(frame_count_, other.frame_count_);
    swap(capacity_frames_, other.capacity_frames_);
    swap(storage_, other.storage_);
}

AudioBufferResult AudioBuffer::create(const AudioFormat& format, BufferLayout layout,
    std::size_t frame_count, std::size_t capacity_frames) noexcept {
    const Status format_status = format.validate();
    if (format_status != Status::Ok) {
        return {format_status, std::nullopt};
    }
    if (frame_count > capacity_frames ||
        (layout != BufferLayout::Interleaved && layout != BufferLayout::Planar) ||
        !std::in_range<std::size_t>(format.channel_count)) {
        return {Status::InvalidArgument, std::nullopt};
    }

    switch (format.representation) {
    case SampleRepresentation::Float32:
        return allocate<float>(format, layout, frame_count, capacity_frames);
    case SampleRepresentation::Signed16:
        return allocate<std::int16_t>(format, layout, frame_count, capacity_frames);
    case SampleRepresentation::Signed32:
        return allocate<std::int32_t>(format, layout, frame_count, capacity_frames);
    }
    return {Status::UnsupportedFormat, std::nullopt};
}

template <typename Scalar>
AudioBufferResult AudioBuffer::allocate(const AudioFormat& format, BufferLayout layout,
    std::size_t frame_count, std::size_t capacity_frames) noexcept {
    const std::size_t channel_count = format.channel_count;
    constexpr auto max_size = std::numeric_limits<std::size_t>::max();
    if (capacity_frames > max_size / channel_count / sizeof(Scalar)) {
        return {Status::InvalidArgument, std::nullopt};
    }

    try {
        AudioBuffer buffer;
        buffer.format_ = format;
        buffer.layout_ = layout;
        buffer.frame_count_ = frame_count;
        buffer.capacity_frames_ = capacity_frames;
        if (capacity_frames != 0) {
            buffer.storage_ = std::make_unique<Scalar[]>(capacity_frames * channel_count);
        }
        return {Status::Ok, std::move(buffer)};
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, std::nullopt};
    }
}

AudioBufferView AudioBuffer::view() const & noexcept {
    const void* data = std::visit([](const auto& storage) -> const void* {
        return storage.get();
    }, storage_);
    return AudioBufferView(format_, layout_, data, frame_count_, capacity_frames_);
}

MutableAudioBufferView AudioBuffer::mutable_view() & noexcept {
    void* data = std::visit([](const auto& storage) -> void* {
        return storage.get();
    }, storage_);
    return MutableAudioBufferView(format_, layout_, data, frame_count_, capacity_frames_);
}

Status AudioBuffer::set_frame_count(std::size_t frame_count) noexcept {
    if (frame_count > capacity_frames_) {
        return Status::InvalidArgument;
    }
    frame_count_ = frame_count;
    return Status::Ok;
}

}
