#include "core/processing_pipeline.hpp"

#include <new>
#include <utility>

namespace audio_toolkit {
namespace {

bool is_cancelled(const std::atomic_bool* cancelled) noexcept {
    return cancelled && cancelled->load(std::memory_order_relaxed);
}

bool same_format(const AudioFormat& left, const AudioFormat& right) noexcept {
    return left.sample_rate_hz == right.sample_rate_hz &&
        left.channel_count == right.channel_count &&
        left.representation == right.representation &&
        left.channel_map == right.channel_map;
}

class Operation {
public:
    Operation(std::unique_ptr<AudioSource> source, std::vector<PipelineStage> stages,
        const std::atomic_bool* cancelled) noexcept
        : source_(std::move(source)), stages_(std::move(stages)), cancelled_(cancelled) {}

    ~Operation() {
        // Do not finalize a failed or cancelled sink. Its destructor releases
        // the destination, which remains partial and must be discarded.
        sink_.reset();
        while (!stages_.empty()) {
            stages_.pop_back();
        }
        if (source_) {
            (void)source_->close();
        }
    }

    PipelineResult run(PipelineSinkFactory& factory, std::size_t max_frames) {
        if (!source_ || !factory || max_frames == 0) {
            return result(Status::InvalidArgument);
        }
        if (is_cancelled(cancelled_)) {
            return result(Status::Cancelled);
        }
        const AudioFormat& format = source_->format();
        const Status valid = format.validate();
        if (valid != Status::Ok) {
            return result(valid);
        }
        scratch_.reserve(stages_.size());
        for (auto& stage : stages_) {
            if (is_cancelled(cancelled_)) {
                return result(Status::Cancelled);
            }
            if (!stage.processor) {
                return result(Status::InvalidArgument);
            }
            // A source may end with a single-frame block. This first
            // implementation does not aggregate or pad short blocks.
            if (stage.processor->capabilities().min_block_frames != 1) {
                return result(Status::UnsupportedFormat);
            }
            const Status prepared = stage.processor->prepare(
                format, BufferLayout::Interleaved, max_frames, stage.parameters);
            if (prepared != Status::Ok) {
                return result(prepared);
            }
            auto buffer = AudioBuffer::create(format, BufferLayout::Interleaved, 0, max_frames);
            if (buffer.status != Status::Ok || !buffer.buffer) {
                return result(buffer.status == Status::Ok ? Status::InternalError : buffer.status);
            }
            scratch_.push_back(std::move(*buffer.buffer));
        }
        if (is_cancelled(cancelled_)) {
            return result(Status::Cancelled);
        }
        auto sink = factory();
        if (sink.status != Status::Ok) {
            return result(sink.status);
        }
        if (!sink.encoder) {
            return result(Status::InternalError);
        }
        sink_ = std::move(sink.encoder);

        for (;;) {
            if (is_cancelled(cancelled_)) {
                return result(Status::Cancelled);
            }
            auto input = source_->read(max_frames);
            if (input.status == Status::EndOfStream) {
                break;
            }
            if (input.status != Status::Ok) {
                return result(input.status);
            }
            if (!input.buffer || input.buffer->frame_count() == 0 ||
                input.buffer->frame_count() > max_frames ||
                input.buffer->view().layout() != BufferLayout::Interleaved ||
                !same_format(input.buffer->view().format(), format)) {
                return result(Status::InternalError);
            }
            ++input_blocks_;
            const Status status = forward(input.buffer->view(), 0);
            if (status != Status::Ok) {
                return result(status);
            }
        }

        for (std::size_t i = 0; i < stages_.size(); ++i) {
            for (;;) {
                if (is_cancelled(cancelled_)) {
                    return result(Status::Cancelled);
                }
                const auto drained = stages_[i].processor->drain(scratch_[i].mutable_view());
                if (drained.status != Status::Ok) {
                    return result(drained.status);
                }
                if (drained.frames != 0) {
                    if (scratch_[i].set_frame_count(drained.frames) != Status::Ok) {
                        return result(Status::InternalError);
                    }
                    ++drain_blocks_;
                    const Status status = forward(scratch_[i].view(), i + 1);
                    if (status != Status::Ok) {
                        return result(status);
                    }
                }
                if (drained.complete) {
                    break;
                }
            }
        }
        if (is_cancelled(cancelled_)) {
            return result(Status::Cancelled);
        }
        const Status sink_status = sink_->close();
        sink_.reset();
        if (sink_status != Status::Ok) {
            return result(sink_status);
        }
        const Status source_status = source_->close();
        source_.reset();
        return result(source_status);
    }

    PipelineResult failure(Status status) const noexcept {
        return result(status);
    }

private:
    Status forward(AudioBufferView view, std::size_t first_stage) noexcept {
        for (std::size_t i = first_stage; i < stages_.size(); ++i) {
            if (is_cancelled(cancelled_)) {
                return Status::Cancelled;
            }
            const auto output = stages_[i].processor->process(view, scratch_[i].mutable_view());
            if (output.status != Status::Ok) {
                return output.status;
            }
            if (output.frames == 0) {
                return Status::Ok;
            }
            if (scratch_[i].set_frame_count(output.frames) != Status::Ok) {
                return Status::InternalError;
            }
            view = scratch_[i].view();
        }
        if (is_cancelled(cancelled_)) {
            return Status::Cancelled;
        }
        return sink_->write(view);
    }

    PipelineResult result(Status status) const noexcept {
        return {status, input_blocks_, drain_blocks_};
    }

    std::unique_ptr<AudioSource> source_;
    std::vector<PipelineStage> stages_;
    std::unique_ptr<AudioEncoder> sink_;
    std::vector<AudioBuffer> scratch_;
    const std::atomic_bool* cancelled_;
    std::size_t input_blocks_ = 0;
    std::size_t drain_blocks_ = 0;
};

}

PipelineResult run_pipeline(std::unique_ptr<AudioSource> source,
    std::vector<PipelineStage> stages, PipelineSinkFactory sink_factory,
    std::size_t max_frames, const std::atomic_bool* cancelled) noexcept {
    Operation operation(std::move(source), std::move(stages), cancelled);
    try {
        return operation.run(sink_factory, max_frames);
    } catch (const std::bad_alloc&) {
        return operation.failure(Status::ResourceExhausted);
    } catch (...) {
        return operation.failure(Status::InternalError);
    }
}

}
