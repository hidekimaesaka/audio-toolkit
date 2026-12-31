#include "core/gain_processor.hpp"

#include <cmath>
#include <limits>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

TEST(GainProcessor, ProcessesLayoutsChannelsAndExactAliasing) {
    for (auto layout : {BufferLayout::Interleaved, BufferLayout::Planar}) {
        for (std::uint32_t channels : {1u, 2u}) {
            for (double gain : {0.0, 0.5, 1.0, 2.0, 16.0}) {
                for (bool in_place : {false, true}) {
                    const AudioFormat format{48000, channels, SampleRepresentation::Float32,
                        std::nullopt};
                    auto input = AudioBuffer::create(format, layout, 3, 3);
                    auto output = AudioBuffer::create(format, layout, 3, 3);
                    ASSERT_TRUE(input.buffer);
                    ASSERT_TRUE(output.buffer);
                    auto writable = input.buffer->mutable_view();
                    for (std::size_t c = 0; c < channels; ++c) {
                        for (std::size_t f = 0; f < 3; ++f) {
                            writable.channel_data<float>(c)[f * writable.frame_stride()] =
                                static_cast<float>(f + 1 + c) / 4.0f;
                        }
                    }
                    GainProcessor processor;
                    ASSERT_EQ(processor.prepare(format, layout, 3, {{"linear_gain", gain}}),
                        Status::Ok);
                    auto destination = in_place ? input.buffer->mutable_view()
                                                : output.buffer->mutable_view();
                    const auto result = processor.process(input.buffer->view(), destination);
                    ASSERT_EQ(result.status, Status::Ok);
                    EXPECT_EQ(result.frames, 3u);
                    for (std::size_t c = 0; c < channels; ++c) {
                        for (std::size_t f = 0; f < 3; ++f) {
                            EXPECT_FLOAT_EQ(destination.channel_data<float>(c)
                                    [f * destination.frame_stride()],
                                static_cast<float>((f + 1 + c) / 4.0 * gain));
                        }
                    }
                    const auto drained = processor.drain(destination);
                    EXPECT_EQ(drained.status, Status::Ok);
                    EXPECT_TRUE(drained.complete);
                    EXPECT_EQ(drained.frames, 0u);
                    EXPECT_EQ(processor.reset(), Status::Ok);
                }
            }
        }
    }
}

TEST(GainProcessor, RejectsInvalidParametersAndIntegerFormats) {
    const AudioFormat format{44100, 1, SampleRepresentation::Float32, std::nullopt};
    for (double gain : {-1.0, 16.01, std::numeric_limits<double>::infinity(),
             -std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        GainProcessor processor;
        EXPECT_EQ(processor.prepare(format, BufferLayout::Interleaved, 1,
            {{"linear_gain", gain}}), Status::InvalidArgument);
    }
    for (auto representation : {SampleRepresentation::Signed16, SampleRepresentation::Signed32}) {
        GainProcessor processor;
        auto integer_format = format;
        integer_format.representation = representation;
        EXPECT_EQ(processor.prepare(integer_format, BufferLayout::Interleaved, 1, {}),
            Status::UnsupportedFormat);
    }
    GainProcessor unknown;
    EXPECT_EQ(unknown.prepare(format, BufferLayout::Interleaved, 1, {{"other", 1}}),
        Status::InvalidArgument);
}

TEST(GainProcessor, DefaultsToUnityAndHandlesFloatOverflow) {
    const AudioFormat format{44100, 1, SampleRepresentation::Float32, std::nullopt};
    auto buffer = AudioBuffer::create(format, BufferLayout::Interleaved, 2, 2);
    ASSERT_TRUE(buffer.buffer);
    auto data = buffer.buffer->mutable_view().channel_data<float>(0);
    data[0] = 0.25f;
    data[1] = -0.75f;
    GainProcessor unity;
    ASSERT_EQ(unity.prepare(format, BufferLayout::Interleaved, 2, {}), Status::Ok);
    ASSERT_EQ(unity.process(buffer.buffer->view(), buffer.buffer->mutable_view()).status, Status::Ok);
    EXPECT_FLOAT_EQ(data[0], 0.25f);
    EXPECT_FLOAT_EQ(data[1], -0.75f);

    GainProcessor boost;
    ASSERT_EQ(boost.prepare(format, BufferLayout::Interleaved, 2, {{"linear_gain", 2}}), Status::Ok);
    data[0] = std::numeric_limits<float>::max();
    data[1] = -std::numeric_limits<float>::max();
    ASSERT_EQ(boost.process(buffer.buffer->view(), buffer.buffer->mutable_view()).status, Status::Ok);
    EXPECT_EQ(data[0], std::numeric_limits<float>::infinity());
    EXPECT_EQ(data[1], -std::numeric_limits<float>::infinity());
}

}
}
