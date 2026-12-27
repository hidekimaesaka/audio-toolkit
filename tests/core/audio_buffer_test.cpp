#include "core/audio_buffer.hpp"

#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

const AudioFormat stereo{48000, 2, SampleRepresentation::Float32,
    std::vector<ChannelId>{ChannelId::FrontLeft, ChannelId::FrontRight}};

static_assert(!std::is_copy_constructible_v<AudioBuffer>);
static_assert(!std::is_copy_assignable_v<AudioBuffer>);
static_assert(std::is_same_v<decltype(std::declval<AudioBufferView>().channel_data<float>(0)),
    const float*>);
static_assert(std::is_same_v<decltype(std::declval<MutableAudioBufferView>().channel_data<float>(0)),
    float*>);

TEST(AudioBuffer, EmptyStorageRetainsFormatWithoutExposingSamples) {
    auto result = AudioBuffer::create(stereo, BufferLayout::Interleaved, 0, 0);
    ASSERT_EQ(result.status, Status::Ok);
    ASSERT_TRUE(result.buffer);

    const auto view = result.buffer->view();
    EXPECT_EQ(view.frame_count(), 0u);
    EXPECT_EQ(view.capacity_frames(), 0u);
    EXPECT_EQ(view.format().sample_rate_hz, 48000u);
    EXPECT_EQ(view.format().channel_map, stereo.channel_map);
    EXPECT_EQ(view.channel_data<float>(0), nullptr);
    EXPECT_EQ(result.buffer->mutable_view().channel_data<float>(0), nullptr);

    const auto [status, empty] = view.slice(0, 0);
    ASSERT_EQ(status, Status::Ok);
    ASSERT_TRUE(empty);
    EXPECT_EQ(empty->channel_data<float>(1), nullptr);
}

TEST(AudioBuffer, InterleavedChannelsShareAnAllocationWithChannelCountStride) {
    auto result = AudioBuffer::create(stereo, BufferLayout::Interleaved, 2, 3);
    ASSERT_TRUE(result.buffer);
    const auto writable = result.buffer->mutable_view();
    ASSERT_NE(writable.channel_data<float>(0), nullptr);
    ASSERT_NE(writable.channel_data<float>(1), nullptr);
    EXPECT_EQ(writable.layout(), BufferLayout::Interleaved);
    EXPECT_EQ(writable.frame_stride(), 2u);
    EXPECT_EQ(writable.channel_data<float>(1), writable.channel_data<float>(0) + 1);
    EXPECT_EQ(writable.channel_data<float>(2), nullptr);
    EXPECT_EQ(writable.channel_data<std::int32_t>(0), nullptr);

    writable.channel_data<float>(0)[writable.frame_stride()] = 0.5f;
    writable.channel_data<float>(1)[writable.frame_stride()] = -0.5f;
    const auto readable = result.buffer->view();
    EXPECT_EQ(readable.channel_data<float>(0)[2], 0.5f);
    EXPECT_EQ(readable.channel_data<float>(1)[2], -0.5f);
}

TEST(AudioBuffer, PlanarChannelsAreSeparatedByCapacityAndKeepOrderInSlices) {
    const AudioFormat format{48000, 2, SampleRepresentation::Signed16, std::nullopt};
    auto result = AudioBuffer::create(format, BufferLayout::Planar, 3, 5);
    ASSERT_TRUE(result.buffer);
    const auto view = result.buffer->mutable_view();
    ASSERT_NE(view.channel_data<std::int16_t>(0), nullptr);
    ASSERT_NE(view.channel_data<std::int16_t>(1), nullptr);
    EXPECT_EQ(view.layout(), BufferLayout::Planar);
    EXPECT_EQ(view.frame_stride(), 1u);
    EXPECT_EQ(view.channel_data<std::int16_t>(1), view.channel_data<std::int16_t>(0) + 5);

    const auto [outer_status, outer] = view.slice(1, 2);
    ASSERT_EQ(outer_status, Status::Ok);
    ASSERT_TRUE(outer);
    const auto [inner_status, inner] = outer->slice(1, 1);
    ASSERT_EQ(inner_status, Status::Ok);
    ASSERT_TRUE(inner);
    EXPECT_EQ(inner->frame_count(), 1u);
    EXPECT_EQ(inner->capacity_frames(), 1u);
    EXPECT_EQ(inner->channel_data<std::int16_t>(0), view.channel_data<std::int16_t>(0) + 2);
    EXPECT_EQ(inner->channel_data<std::int16_t>(1), view.channel_data<std::int16_t>(1) + 2);
}

TEST(AudioBuffer, WritableCapacityCanBePublishedWithoutReallocation) {
    const AudioFormat format{48000, 1, SampleRepresentation::Signed32, std::nullopt};
    auto result = AudioBuffer::create(format, BufferLayout::Planar, 0, 2);
    ASSERT_TRUE(result.buffer);
    auto& buffer = *result.buffer;
    EXPECT_EQ(buffer.view().channel_data<std::int32_t>(0), nullptr);
    {
        const auto view = buffer.mutable_view();
        EXPECT_EQ(view.capacity_frames(), 2u);
        ASSERT_NE(view.channel_data<std::int32_t>(0), nullptr);
        view.channel_data<std::int32_t>(0)[1] = 42;
    }

    EXPECT_EQ(buffer.set_frame_count(3), Status::InvalidArgument);
    EXPECT_EQ(buffer.frame_count(), 0u);
    ASSERT_EQ(buffer.set_frame_count(2), Status::Ok);
    EXPECT_EQ(buffer.view().channel_data<std::int32_t>(0)[1], 42);
}

TEST(AudioBuffer, SliceBoundsUseReadableCountEvenWhenCapacityIsLarger) {
    auto result = AudioBuffer::create(stereo, BufferLayout::Interleaved, 3, 5);
    ASSERT_TRUE(result.buffer);
    const auto view = result.buffer->mutable_view();
    const auto [status, slice] = view.slice(1, 2);
    ASSERT_EQ(status, Status::Ok);
    ASSERT_TRUE(slice);
    EXPECT_EQ(slice->channel_data<float>(1), view.channel_data<float>(1) + 2);
    EXPECT_EQ(slice->capacity_frames(), 2u);
    EXPECT_EQ(view.slice(3, 1).first, Status::InvalidArgument);
    EXPECT_EQ(view.slice(4, 0).first, Status::InvalidArgument);
    EXPECT_EQ(view.slice(1, std::numeric_limits<std::size_t>::max()).first,
        Status::InvalidArgument);
    EXPECT_FALSE(view.slice(1, 3).second);

    const auto [end_status, end] = view.slice(3, 0);
    ASSERT_EQ(end_status, Status::Ok);
    ASSERT_TRUE(end);
    EXPECT_EQ(end->channel_data<float>(1), nullptr);
}

TEST(AudioBuffer, MoveTransfersOwnershipAndEmptiesSource) {
    auto destination = AudioBuffer::create(stereo, BufferLayout::Interleaved, 1, 1);
    ASSERT_TRUE(destination.buffer);
    {
        auto source = AudioBuffer::create(stereo, BufferLayout::Planar, 2, 3);
        ASSERT_TRUE(source.buffer);
        source.buffer->mutable_view().channel_data<float>(1)[1] = 0.75f;

        AudioBuffer moved(std::move(*source.buffer));
        EXPECT_EQ(source.buffer->frame_count(), 0u);
        EXPECT_EQ(source.buffer->capacity_frames(), 0u);
        EXPECT_EQ(source.buffer->view().channel_data<float>(1), nullptr);

        *destination.buffer = std::move(moved);
        EXPECT_EQ(moved.frame_count(), 0u);
        EXPECT_EQ(moved.capacity_frames(), 0u);
    }

    const auto view = destination.buffer->view();
    EXPECT_EQ(view.layout(), BufferLayout::Planar);
    EXPECT_EQ(view.frame_count(), 2u);
    EXPECT_EQ(view.capacity_frames(), 3u);
    EXPECT_EQ(view.channel_data<float>(1)[1], 0.75f);
}

TEST(AudioBuffer, RejectsInvalidDimensionsLayoutAndFormat) {
    EXPECT_EQ(AudioBuffer::create(stereo, BufferLayout::Planar, 2, 1).status,
        Status::InvalidArgument);
    EXPECT_EQ(AudioBuffer::create(stereo, static_cast<BufferLayout>(99), 0, 0).status,
        Status::InvalidArgument);
    const AudioFormat invalid{0, 1, SampleRepresentation::Float32, std::nullopt};
    EXPECT_EQ(AudioBuffer::create(invalid, BufferLayout::Planar, 0, 0).status,
        Status::InvalidArgument);
}

TEST(AudioBuffer, RejectsScalarCountAndByteSizeOverflowBeforeAllocation) {
    constexpr auto max_size = std::numeric_limits<std::size_t>::max();
    const auto scalar_overflow = AudioBuffer::create(stereo, BufferLayout::Planar, 0, max_size);
    EXPECT_EQ(scalar_overflow.status, Status::InvalidArgument);
    EXPECT_FALSE(scalar_overflow.buffer);

    const AudioFormat mono{48000, 1, SampleRepresentation::Float32, std::nullopt};
    const auto bytes_overflow = AudioBuffer::create(
        mono, BufferLayout::Interleaved, 0, max_size / sizeof(float) + 1);
    EXPECT_EQ(bytes_overflow.status, Status::InvalidArgument);
    EXPECT_FALSE(bytes_overflow.buffer);
}

}
}
