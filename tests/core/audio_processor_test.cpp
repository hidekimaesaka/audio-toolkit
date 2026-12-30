#include "core/audio_processor.hpp"

#include <limits>
#include <vector>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

class TestProcessor final : public AudioProcessor {
public:
    ProcessorCapabilities cap{
        .id = "test",
        .name = "Test processor",
        .representations = {SampleRepresentation::Float32},
        .layouts = {BufferLayout::Interleaved},
        .min_channels = 1,
        .max_channels = 2,
        .min_block_frames = 1,
        .max_block_frames = 16,
        .aliasing = Aliasing::Exact,
        .supports_reset = true,
        .parameters = {{"value", "", 0, 1, 0.5, false}},
    };
    Status process_status = Status::Ok;
    Status prepare_status = Status::Ok;
    Status drain_status = Status::Ok;
    Status reset_status = Status::Ok;
    bool bad_count = false;
    unsigned tail_blocks = 0;
    unsigned calls = 0;
    double prepared_value = -1;
    const ProcessorCapabilities& capabilities() const noexcept override { return cap; }

private:
    Status on_prepare(const AudioFormat&, BufferLayout, std::size_t,
        const std::vector<ParameterValue>& parameters) noexcept override {
        if (!parameters.empty()) {
            prepared_value = parameters[0].value;
        }
        return prepare_status;
    }
    ProcessResult on_process(AudioBufferView input, MutableAudioBufferView output) noexcept override {
        ++calls;
        if (process_status != Status::Ok) {
            return {process_status, 1};
        }
        for (std::size_t channel = 0; channel < input.format().channel_count; ++channel) {
            for (std::size_t frame = 0; frame < input.frame_count(); ++frame) {
                output.channel_data<float>(channel)[frame * output.frame_stride()] =
                    input.channel_data<float>(channel)[frame * input.frame_stride()];
            }
        }
        return {Status::Ok, bad_count ? output.capacity_frames() + 1 : input.frame_count()};
    }
    DrainResult on_drain(MutableAudioBufferView) noexcept override {
        if (drain_status != Status::Ok) {
            return {drain_status, 1, false};
        }
        if (tail_blocks != 0) {
            --tail_blocks;
            return {Status::Ok, 1, false};
        }
        return {Status::Ok, 0, true};
    }
    Status on_reset() noexcept override { return reset_status; }
};

const AudioFormat format{48000, 2, SampleRepresentation::Float32, std::nullopt};

TEST(AudioProcessor, EnforcesLifecycleAndReset) {
    TestProcessor processor;
    auto input = AudioBuffer::create(format, BufferLayout::Interleaved, 4, 4);
    auto output = AudioBuffer::create(format, BufferLayout::Interleaved, 0, 4);
    ASSERT_TRUE(input.buffer);
    ASSERT_TRUE(output.buffer);
    EXPECT_EQ(processor.process(input.buffer->view(), output.buffer->mutable_view()).status,
        Status::InvalidArgument);
    ASSERT_EQ(processor.prepare(format, BufferLayout::Interleaved, 4, {}), Status::Ok);
    EXPECT_DOUBLE_EQ(processor.prepared_value, 0.5);
    EXPECT_EQ(processor.state(), ProcessorState::Prepared);
    auto result = processor.process(input.buffer->view(), output.buffer->mutable_view());
    EXPECT_EQ(result.status, Status::Ok);
    EXPECT_EQ(result.frames, 4u);
    EXPECT_EQ(processor.state(), ProcessorState::Processing);
    auto drain = processor.drain(output.buffer->mutable_view());
    EXPECT_EQ(drain.status, Status::Ok);
    EXPECT_TRUE(drain.complete);
    EXPECT_EQ(processor.state(), ProcessorState::Completed);
    EXPECT_EQ(processor.process(input.buffer->view(), output.buffer->mutable_view()).status,
        Status::InvalidArgument);
    EXPECT_EQ(processor.reset(), Status::Ok);
    EXPECT_EQ(processor.state(), ProcessorState::Prepared);
    EXPECT_EQ(processor.cancel(), Status::Ok);
    EXPECT_EQ(processor.state(), ProcessorState::Cancelled);
    EXPECT_EQ(processor.reset(), Status::InvalidArgument);
}

TEST(AudioProcessor, RejectsInvalidParametersAndFormatsBeforePreparing) {
    for (const auto& parameters : std::vector<std::vector<ParameterValue>>{
             {{"value", -1}}, {{"value", std::numeric_limits<double>::infinity()}},
             {{"unknown", 0}}, {{"value", 0.5}, {"value", 0.5}}}) {
        TestProcessor processor;
        EXPECT_EQ(processor.prepare(format, BufferLayout::Interleaved, 4, parameters),
            Status::InvalidArgument);
        EXPECT_EQ(processor.state(), ProcessorState::Failed);
    }
    TestProcessor processor;
    EXPECT_EQ(processor.prepare(format, BufferLayout::Planar, 4, {}),
        Status::UnsupportedFormat);
}

TEST(AudioProcessor, ValidatesCapacityFormatAndAliasingBeforeCallback) {
    TestProcessor processor;
    ASSERT_EQ(processor.prepare(format, BufferLayout::Interleaved, 8, {}), Status::Ok);
    auto input = AudioBuffer::create(format, BufferLayout::Interleaved, 8, 8);
    auto small = AudioBuffer::create(format, BufferLayout::Interleaved, 0, 4);
    ASSERT_TRUE(input.buffer);
    ASSERT_TRUE(small.buffer);
    EXPECT_EQ(processor.process(input.buffer->view(), small.buffer->mutable_view()).status,
        Status::InvalidArgument);
    const auto input_slice = input.buffer->view().slice(0, 4);
    auto partial = input.buffer->mutable_view().slice(1, 4);
    ASSERT_TRUE(input_slice.second);
    ASSERT_TRUE(partial.second);
    EXPECT_EQ(processor.process(*input_slice.second, *partial.second).status,
        Status::InvalidArgument);
    EXPECT_EQ(processor.calls, 0u);
    EXPECT_EQ(processor.process(input.buffer->view(), input.buffer->mutable_view()).status,
        Status::Ok);
    EXPECT_EQ(processor.calls, 1u);
}

TEST(AudioProcessor, ProcessingFailuresAreTerminalAndOutputIsNotReported) {
    TestProcessor processor;
    ASSERT_EQ(processor.prepare(format, BufferLayout::Interleaved, 4, {}), Status::Ok);
    auto input = AudioBuffer::create(format, BufferLayout::Interleaved, 4, 4);
    auto output = AudioBuffer::create(format, BufferLayout::Interleaved, 0, 4);
    ASSERT_TRUE(input.buffer);
    ASSERT_TRUE(output.buffer);
    processor.process_status = Status::IoError;
    const auto result = processor.process(input.buffer->view(), output.buffer->mutable_view());
    EXPECT_EQ(result.status, Status::IoError);
    EXPECT_EQ(result.frames, 0u);
    EXPECT_EQ(processor.state(), ProcessorState::Failed);
    EXPECT_EQ(processor.reset(), Status::InvalidArgument);
    EXPECT_EQ(processor.drain(output.buffer->mutable_view()).status, Status::InvalidArgument);
}

TEST(AudioProcessor, InvalidReturnedFrameCountFailsTheInstance) {
    TestProcessor processor;
    ASSERT_EQ(processor.prepare(format, BufferLayout::Interleaved, 4, {}), Status::Ok);
    auto input = AudioBuffer::create(format, BufferLayout::Interleaved, 4, 4);
    auto output = AudioBuffer::create(format, BufferLayout::Interleaved, 0, 4);
    ASSERT_TRUE(input.buffer);
    ASSERT_TRUE(output.buffer);
    processor.bad_count = true;
    EXPECT_EQ(processor.process(input.buffer->view(), output.buffer->mutable_view()).status,
        Status::InternalError);
    EXPECT_EQ(processor.state(), ProcessorState::Failed);
}

TEST(AudioProcessor, DrainsTailUntilCompleteAndRejectsFurtherCalls) {
    TestProcessor processor;
    processor.cap.stateful = true;
    processor.cap.has_tail = true;
    processor.tail_blocks = 2;
    ASSERT_EQ(processor.prepare(format, BufferLayout::Interleaved, 4, {}), Status::Ok);
    auto output = AudioBuffer::create(format, BufferLayout::Interleaved, 0, 4);
    ASSERT_TRUE(output.buffer);
    for (unsigned i = 0; i < 2; ++i) {
        const auto result = processor.drain(output.buffer->mutable_view());
        EXPECT_EQ(result.status, Status::Ok);
        EXPECT_EQ(result.frames, 1u);
        EXPECT_FALSE(result.complete);
        EXPECT_EQ(processor.state(), ProcessorState::Draining);
    }
    const auto final = processor.drain(output.buffer->mutable_view());
    EXPECT_EQ(final.status, Status::Ok);
    EXPECT_TRUE(final.complete);
    EXPECT_EQ(processor.state(), ProcessorState::Completed);
    EXPECT_EQ(processor.drain(output.buffer->mutable_view()).status, Status::InvalidArgument);
}

TEST(AudioProcessor, PrepareAndDrainFailuresAreTerminal) {
    TestProcessor failing_prepare;
    failing_prepare.prepare_status = Status::ResourceExhausted;
    EXPECT_EQ(failing_prepare.prepare(format, BufferLayout::Interleaved, 4, {}),
        Status::ResourceExhausted);
    EXPECT_EQ(failing_prepare.state(), ProcessorState::Failed);
    EXPECT_EQ(failing_prepare.prepare(format, BufferLayout::Interleaved, 4, {}),
        Status::InvalidArgument);

    TestProcessor failing_drain;
    ASSERT_EQ(failing_drain.prepare(format, BufferLayout::Interleaved, 4, {}), Status::Ok);
    failing_drain.drain_status = Status::IoError;
    auto output = AudioBuffer::create(format, BufferLayout::Interleaved, 0, 4);
    ASSERT_TRUE(output.buffer);
    const auto result = failing_drain.drain(output.buffer->mutable_view());
    EXPECT_EQ(result.status, Status::IoError);
    EXPECT_EQ(result.frames, 0u);
    EXPECT_FALSE(result.complete);
    EXPECT_EQ(failing_drain.state(), ProcessorState::Failed);
}

TEST(AudioProcessor, RejectsTailFromProcessorWithoutTailCapability) {
    TestProcessor processor;
    processor.tail_blocks = 1;
    ASSERT_EQ(processor.prepare(format, BufferLayout::Interleaved, 4, {}), Status::Ok);
    auto output = AudioBuffer::create(format, BufferLayout::Interleaved, 0, 4);
    ASSERT_TRUE(output.buffer);
    EXPECT_EQ(processor.drain(output.buffer->mutable_view()).status, Status::InternalError);
    EXPECT_EQ(processor.state(), ProcessorState::Failed);
}

TEST(AudioProcessor, FailedResetIsTerminal) {
    TestProcessor processor;
    ASSERT_EQ(processor.prepare(format, BufferLayout::Interleaved, 4, {}), Status::Ok);
    auto output = AudioBuffer::create(format, BufferLayout::Interleaved, 0, 4);
    ASSERT_TRUE(output.buffer);
    ASSERT_EQ(processor.drain(output.buffer->mutable_view()).status, Status::Ok);
    processor.reset_status = Status::InternalError;
    EXPECT_EQ(processor.reset(), Status::InternalError);
    EXPECT_EQ(processor.state(), ProcessorState::Failed);
}

TEST(AudioProcessor, RejectsMalformedCapabilitiesAndUsesExplicitParameterValue) {
    TestProcessor bad_descriptor;
    bad_descriptor.cap.parameters[0].default_value = 2;
    EXPECT_EQ(bad_descriptor.prepare(format, BufferLayout::Interleaved, 4, {}),
        Status::InvalidArgument);
    EXPECT_EQ(bad_descriptor.state(), ProcessorState::Failed);

    TestProcessor processor;
    ASSERT_EQ(processor.prepare(format, BufferLayout::Interleaved, 4, {{"value", 0.75}}),
        Status::Ok);
    EXPECT_DOUBLE_EQ(processor.prepared_value, 0.75);
}

TEST(AudioProcessor, RejectsAliasingWhenNotAdvertised) {
    TestProcessor processor;
    processor.cap.aliasing = Aliasing::None;
    ASSERT_EQ(processor.prepare(format, BufferLayout::Interleaved, 4, {}), Status::Ok);
    auto buffer = AudioBuffer::create(format, BufferLayout::Interleaved, 4, 4);
    ASSERT_TRUE(buffer.buffer);
    EXPECT_EQ(processor.process(buffer.buffer->view(), buffer.buffer->mutable_view()).status,
        Status::InvalidArgument);
    EXPECT_EQ(processor.calls, 0u);
    EXPECT_EQ(processor.state(), ProcessorState::Prepared);
}

}
}
