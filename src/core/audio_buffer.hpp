#ifndef AUDIO_TOOLKIT_CORE_AUDIO_BUFFER_HPP
#define AUDIO_TOOLKIT_CORE_AUDIO_BUFFER_HPP

#include "core/audio_format.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

namespace audio_toolkit {

enum class BufferLayout {
    Interleaved,
    Planar,
};

// Borrows a buffer for synchronous use. A move, destruction, or change to
// the owner's frame count invalidates the borrow, including any slices.
template <bool writable>
class BasicAudioBufferView {
public:
    [[nodiscard]] const AudioFormat& format() const noexcept { return *format_; }
    [[nodiscard]] BufferLayout layout() const noexcept { return layout_; }
    [[nodiscard]] std::size_t frame_count() const noexcept { return frame_count_; }
    [[nodiscard]] std::size_t capacity_frames() const noexcept { return capacity_frames_; }
    [[nodiscard]] std::size_t frame_stride() const noexcept {
        return layout_ == BufferLayout::Planar ? 1 : format_->channel_count;
    }

    // Views constructed by AudioBuffer retain the allocation identity. This
    // permits conservative alias checks without comparing unrelated pointers.
    template <bool other_writable>
    [[nodiscard]] bool overlaps(const BasicAudioBufferView<other_writable>& other) const noexcept {
        const std::size_t length = writable ? capacity_frames_ : frame_count_;
        const std::size_t other_length =
            other_writable ? other.capacity_frames_ : other.frame_count_;
        if (!data_ || data_ != other.data_ || length == 0 || other_length == 0) {
            return false;
        }
        return first_frame_ < other.first_frame_ + other_length &&
            other.first_frame_ < first_frame_ + length;
    }

    template <bool other_writable>
    [[nodiscard]] bool same_range(const BasicAudioBufferView<other_writable>& other) const noexcept {
        const std::size_t length = writable ? capacity_frames_ : frame_count_;
        const std::size_t other_length =
            other_writable ? other.capacity_frames_ : other.frame_count_;
        return data_ == other.data_ && first_frame_ == other.first_frame_ &&
            length == other_length && layout_ == other.layout_;
    }

    // Returns the first scalar of a channel, or null for an inaccessible
    // channel, a representation mismatch, or an empty accessible range.
    template <typename Scalar>
    [[nodiscard]] std::conditional_t<writable, Scalar*, const Scalar*>
    channel_data(std::size_t channel) const noexcept {
        static_assert(std::is_same_v<Scalar, float> ||
            std::is_same_v<Scalar, std::int16_t> ||
            std::is_same_v<Scalar, std::int32_t>);
        if constexpr (std::is_same_v<Scalar, float>) {
            if (format_->representation != SampleRepresentation::Float32) {
                return nullptr;
            }
        } else if constexpr (std::is_same_v<Scalar, std::int16_t>) {
            if (format_->representation != SampleRepresentation::Signed16) {
                return nullptr;
            }
        } else {
            if (format_->representation != SampleRepresentation::Signed32) {
                return nullptr;
            }
        }

        const std::size_t accessible_frames = writable ? capacity_frames_ : frame_count_;
        if (accessible_frames == 0 || channel >= format_->channel_count) {
            return nullptr;
        }

        // Slice bounds and the checked allocation size keep both layout
        // formulas strictly below the total number of allocated scalars.
        const std::size_t offset = layout_ == BufferLayout::Planar
            ? channel * plane_capacity_ + first_frame_
            : first_frame_ * frame_stride() + channel;
        using SamplePointer = std::conditional_t<writable, Scalar*, const Scalar*>;
        return static_cast<SamplePointer>(data_) + offset;
    }

    // Slices expose exactly count frames, even for a writable view. On
    // failure the returned view is disengaged.
    [[nodiscard]] auto slice(std::size_t first_frame, std::size_t count) const noexcept {
        using Result = std::pair<Status, std::optional<BasicAudioBufferView>>;
        if (first_frame > frame_count_ || count > frame_count_ - first_frame) {
            return Result{Status::InvalidArgument, std::nullopt};
        }

        BasicAudioBufferView result = *this;
        result.first_frame_ += first_frame;
        result.frame_count_ = count;
        result.capacity_frames_ = count;
        return Result{Status::Ok, result};
    }

private:
    template <bool>
    friend class BasicAudioBufferView;
    friend class AudioBuffer;
    using DataPointer = std::conditional_t<writable, void*, const void*>;

    BasicAudioBufferView(const AudioFormat& format, BufferLayout layout,
        DataPointer data, std::size_t frame_count, std::size_t capacity_frames) noexcept
        : format_(&format), layout_(layout), data_(data), frame_count_(frame_count),
          capacity_frames_(capacity_frames), plane_capacity_(capacity_frames) {}

    const AudioFormat* format_;
    BufferLayout layout_;
    DataPointer data_;
    std::size_t frame_count_;
    std::size_t capacity_frames_;
    std::size_t plane_capacity_;
    std::size_t first_frame_ = 0;
};

using AudioBufferView = BasicAudioBufferView<false>;
using MutableAudioBufferView = BasicAudioBufferView<true>;

struct AudioBufferResult;

class AudioBuffer {
public:
    AudioBuffer(AudioBuffer&& other) noexcept;
    AudioBuffer& operator=(AudioBuffer&& other) noexcept;

    // Allocates zero-initialized, naturally aligned storage. The initial
    // frame count identifies the readable prefix of the allocation.
    [[nodiscard]] static AudioBufferResult create(const AudioFormat& format,
        BufferLayout layout, std::size_t frame_count, std::size_t capacity_frames) noexcept;

    [[nodiscard]] std::size_t frame_count() const noexcept { return frame_count_; }
    [[nodiscard]] std::size_t capacity_frames() const noexcept { return capacity_frames_; }
    [[nodiscard]] AudioBufferView view() const & noexcept;
    AudioBufferView view() const && = delete;
    [[nodiscard]] MutableAudioBufferView mutable_view() & noexcept;

    // Publishes the readable prefix without changing the allocation. A
    // change to the count invalidates all existing views.
    [[nodiscard]] Status set_frame_count(std::size_t frame_count) noexcept;

private:
    AudioBuffer() = default;
    void swap(AudioBuffer& other) noexcept;

    template <typename Scalar>
    [[nodiscard]] static AudioBufferResult allocate(const AudioFormat& format,
        BufferLayout layout, std::size_t frame_count, std::size_t capacity_frames) noexcept;

    AudioFormat format_;
    BufferLayout layout_ = BufferLayout::Interleaved;
    std::size_t frame_count_ = 0;
    std::size_t capacity_frames_ = 0;
    std::variant<std::unique_ptr<float[]>, std::unique_ptr<std::int16_t[]>,
        std::unique_ptr<std::int32_t[]>> storage_;
};

struct AudioBufferResult {
    Status status;
    std::optional<AudioBuffer> buffer;
};

}

#endif
