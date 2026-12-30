#include "core/processing_pipeline.hpp"

#include <atomic>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

struct Trace {
    unsigned reads = 0;
    unsigned source_closes = 0;
    unsigned sink_opens = 0;
    unsigned sink_closes = 0;
    unsigned sink_destroys = 0;
    unsigned writes = 0;
    Status read_error = Status::Ok;
    Status write_error = Status::Ok;
    Status close_error = Status::Ok;
    std::atomic_bool* cancel_after_write = nullptr;
    std::vector<float> samples;
    std::vector<int> cleanup;
};

const AudioFormat format{48000, 1, SampleRepresentation::Float32, std::nullopt};

class FakeSource final : public AudioSource {
public:
    FakeSource(std::shared_ptr<Trace> trace, std::vector<std::size_t> sizes)
        : trace_(std::move(trace)), sizes_(std::move(sizes)) {}
    const AudioFormat& format() const noexcept override { return ::audio_toolkit::format; }
    AudioBufferResult read(std::size_t max_frames) noexcept override {
        ++trace_->reads;
        if (trace_->read_error != Status::Ok) {
            return {trace_->read_error, std::nullopt};
        }
        if (next_ == sizes_.size()) {
            return {Status::EndOfStream, std::nullopt};
        }
        const auto size = sizes_[next_++];
        if (size > max_frames) {
            return {Status::InvalidArgument, std::nullopt};
        }
        auto result = AudioBuffer::create(format(), BufferLayout::Interleaved, size, size);
        if (result.buffer) {
            float* data = result.buffer->mutable_view().channel_data<float>(0);
            for (std::size_t i = 0; i < size; ++i) {
                data[i] = 1;
            }
        }
        return result;
    }
    Status close() noexcept override {
        if (!closed_) {
            ++trace_->source_closes;
            trace_->cleanup.push_back(0);
            closed_ = true;
        }
        return Status::Ok;
    }
private:
    std::shared_ptr<Trace> trace_;
    std::vector<std::size_t> sizes_;
    std::size_t next_ = 0;
    bool closed_ = false;
};

class FakeSink final : public AudioEncoder {
public:
    explicit FakeSink(std::shared_ptr<Trace> trace) : trace_(std::move(trace)) {}
    ~FakeSink() override {
        ++trace_->sink_destroys;
        trace_->cleanup.push_back(3);
    }
    Status write(AudioBufferView block) noexcept override {
        ++trace_->writes;
        if (trace_->write_error != Status::Ok) {
            return trace_->write_error;
        }
        try {
            const float* data = block.channel_data<float>(0);
            for (std::size_t i = 0; i < block.frame_count(); ++i) {
                trace_->samples.push_back(data[i]);
            }
        } catch (...) {
            return Status::ResourceExhausted;
        }
        if (trace_->cancel_after_write) {
            trace_->cancel_after_write->store(true);
        }
        return Status::Ok;
    }
    Status close() noexcept override {
        ++trace_->sink_closes;
        return trace_->close_error;
    }
private:
    std::shared_ptr<Trace> trace_;
};

class AddProcessor final : public AudioProcessor {
public:
    explicit AddProcessor(float add, bool tail = false) : add_(add), tail_(tail) {
        cap_.has_tail = tail;
        cap_.stateful = tail;
    }
    ~AddProcessor() override {
        if (cleanup_) {
            cleanup_->push_back(cleanup_id_);
        }
    }
    const ProcessorCapabilities& capabilities() const noexcept override { return cap_; }
    Status prepare_error = Status::Ok;
    Status process_error = Status::Ok;
    void record_cleanup(std::vector<int>& cleanup, int id) noexcept {
        cleanup_ = &cleanup;
        cleanup_id_ = id;
    }
private:
    Status on_prepare(const AudioFormat&, BufferLayout, std::size_t,
        const std::vector<ParameterValue>&) noexcept override { return prepare_error; }
    ProcessResult on_process(AudioBufferView in, MutableAudioBufferView out) noexcept override {
        if (process_error != Status::Ok) {
            return {process_error, 0};
        }
        for (std::size_t i = 0; i < in.frame_count(); ++i) {
            out.channel_data<float>(0)[i] = in.channel_data<float>(0)[i] + add_;
        }
        return {Status::Ok, in.frame_count()};
    }
    DrainResult on_drain(MutableAudioBufferView out) noexcept override {
        if (tail_ && !drained_) {
            drained_ = true;
            out.channel_data<float>(0)[0] = add_;
            return {Status::Ok, 1, false};
        }
        return {Status::Ok, 0, true};
    }
    Status on_reset() noexcept override { return Status::InvalidArgument; }
    ProcessorCapabilities cap_{
        .id = "add",
        .name = "Test add",
        .representations = {SampleRepresentation::Float32},
        .layouts = {BufferLayout::Interleaved},
        .min_block_frames = 1,
        .max_block_frames = 16,
    };
    float add_;
    bool tail_;
    bool drained_ = false;
    std::vector<int>* cleanup_ = nullptr;
    int cleanup_id_ = 0;
};

PipelineSinkFactory factory(const std::shared_ptr<Trace>& trace) {
    return [trace]() -> AudioEncoderResult {
        ++trace->sink_opens;
        return {Status::Ok, std::make_unique<FakeSink>(trace)};
    };
}

TEST(ProcessingPipeline, ProcessesShortBlocksAndForwardsTailsInOrder) {
    auto trace = std::make_shared<Trace>();
    std::vector<PipelineStage> stages;
    stages.push_back({std::make_unique<AddProcessor>(2, true), {}});
    stages.push_back({std::make_unique<AddProcessor>(3, true), {}});
    const auto result = run_pipeline(std::make_unique<FakeSource>(trace,
        std::vector<std::size_t>{4, 1}), std::move(stages), factory(trace), 4);
    EXPECT_EQ(result.status, Status::Ok);
    EXPECT_EQ(result.input_blocks, 2u);
    EXPECT_EQ(result.drain_blocks, 2u);
    EXPECT_EQ(trace->samples, (std::vector<float>{6, 6, 6, 6, 6, 5, 3}));
    EXPECT_EQ(trace->sink_closes, 1u);
    EXPECT_EQ(trace->sink_destroys, 1u);
    EXPECT_EQ(trace->source_closes, 1u);
}

TEST(ProcessingPipeline, HandlesEmptyInputAndEmptyChain) {
    auto trace = std::make_shared<Trace>();
    const auto result = run_pipeline(std::make_unique<FakeSource>(trace,
        std::vector<std::size_t>{}), {}, factory(trace), 4);
    EXPECT_EQ(result.status, Status::Ok);
    EXPECT_EQ(result.input_blocks, 0u);
    EXPECT_EQ(trace->writes, 0u);
    EXPECT_EQ(trace->sink_closes, 1u);
}

TEST(ProcessingPipeline, FailedPrepareDoesNotConsumeInputOrOpenSink) {
    auto trace = std::make_shared<Trace>();
    auto processor = std::make_unique<AddProcessor>(1);
    processor->prepare_error = Status::InvalidArgument;
    std::vector<PipelineStage> stages;
    stages.push_back({std::move(processor), {}});
    const auto result = run_pipeline(std::make_unique<FakeSource>(trace,
        std::vector<std::size_t>{1}), std::move(stages), factory(trace), 4);
    EXPECT_EQ(result.status, Status::InvalidArgument);
    EXPECT_EQ(trace->reads, 0u);
    EXPECT_EQ(trace->sink_opens, 0u);
    EXPECT_EQ(trace->source_closes, 1u);
}

TEST(ProcessingPipeline, ProcessorFailureNeverForwardsPartialOutput) {
    auto trace = std::make_shared<Trace>();
    auto processor = std::make_unique<AddProcessor>(1);
    processor->process_error = Status::InternalError;
    std::vector<PipelineStage> stages;
    stages.push_back({std::move(processor), {}});
    const auto result = run_pipeline(std::make_unique<FakeSource>(trace,
        std::vector<std::size_t>{1}), std::move(stages), factory(trace), 4);
    EXPECT_EQ(result.status, Status::InternalError);
    EXPECT_EQ(trace->writes, 0u);
    EXPECT_EQ(trace->sink_closes, 0u);
    EXPECT_EQ(trace->sink_destroys, 1u);
    EXPECT_EQ(trace->source_closes, 1u);
}

TEST(ProcessingPipeline, SinkFailureAndCancellationDoNotFinalizeOutput) {
    for (bool cancel : {false, true}) {
        auto trace = std::make_shared<Trace>();
        std::atomic_bool flag{false};
        if (cancel) {
            trace->cancel_after_write = &flag;
        } else {
            trace->write_error = Status::IoError;
        }
        const auto result = run_pipeline(std::make_unique<FakeSource>(trace,
            std::vector<std::size_t>{1, 1}), {}, factory(trace), 4, &flag);
        EXPECT_EQ(result.status, cancel ? Status::Cancelled : Status::IoError);
        EXPECT_EQ(trace->reads, 1u);
        EXPECT_EQ(trace->sink_closes, 0u);
        EXPECT_EQ(trace->sink_destroys, 1u);
        EXPECT_EQ(trace->source_closes, 1u);
    }
}

TEST(ProcessingPipeline, ReportsSourceAndFinalizationFailures) {
    for (bool source_error : {false, true}) {
        auto trace = std::make_shared<Trace>();
        if (source_error) {
            trace->read_error = Status::IoError;
        } else {
            trace->close_error = Status::IoError;
        }
        const auto result = run_pipeline(std::make_unique<FakeSource>(trace,
            std::vector<std::size_t>{}), {}, factory(trace), 4);
        EXPECT_EQ(result.status, Status::IoError);
        EXPECT_EQ(trace->sink_closes, source_error ? 0u : 1u);
        EXPECT_EQ(trace->source_closes, 1u);
    }
}

TEST(ProcessingPipeline, CleansUpSinkAndProcessorsInReverseOrderOnFailure) {
    auto trace = std::make_shared<Trace>();
    trace->cleanup.reserve(4);
    auto first = std::make_unique<AddProcessor>(1);
    auto second = std::make_unique<AddProcessor>(2);
    first->record_cleanup(trace->cleanup, 1);
    second->record_cleanup(trace->cleanup, 2);
    second->process_error = Status::InternalError;
    std::vector<PipelineStage> stages;
    stages.push_back({std::move(first), {}});
    stages.push_back({std::move(second), {}});
    const auto result = run_pipeline(std::make_unique<FakeSource>(trace,
        std::vector<std::size_t>{1}), std::move(stages), factory(trace), 4);
    EXPECT_EQ(result.status, Status::InternalError);
    EXPECT_EQ(trace->cleanup, (std::vector<int>{3, 2, 1, 0}));
}

}
}
