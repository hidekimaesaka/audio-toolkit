#ifndef AUDIO_TOOLKIT_CORE_PROCESSING_PIPELINE_HPP
#define AUDIO_TOOLKIT_CORE_PROCESSING_PIPELINE_HPP

#include "core/audio_processor.hpp"
#include "core/io/audio_io.hpp"

#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

namespace audio_toolkit {

struct PipelineStage {
    std::unique_ptr<AudioProcessor> processor;
    std::vector<ParameterValue> parameters;
};

struct PipelineResult {
    Status status;
    std::size_t input_blocks;
    std::size_t drain_blocks;
};

// The factory is invoked only after all processors and scratch buffers are
// prepared. A failed or cancelled run destroys the sink without close(),
// leaving any partial destination uncommitted. Source and sink ownership is
// consumed by the operation. Calls are serial; cancellation is observed
// between calls. This initial pipeline requires interleaved buffers and
// processors able to accept single-frame blocks.
using PipelineSinkFactory = std::function<AudioEncoderResult()>;

[[nodiscard]] PipelineResult run_pipeline(std::unique_ptr<AudioSource> source,
    std::vector<PipelineStage> stages, PipelineSinkFactory sink_factory,
    std::size_t max_frames, const std::atomic_bool* cancelled = nullptr) noexcept;

}

#endif
