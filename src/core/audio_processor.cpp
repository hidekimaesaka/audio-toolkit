#include "core/audio_processor.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <utility>

namespace audio_toolkit {
namespace {

bool same_format(const AudioFormat& a, const AudioFormat& b) noexcept {
    return a.sample_rate_hz == b.sample_rate_hz &&
        a.channel_count == b.channel_count &&
        a.representation == b.representation && a.channel_map == b.channel_map;
}

}

Status validate_parameters(const std::vector<ParameterDescriptor>& descriptors,
    const std::vector<ParameterValue>& values) noexcept {
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto& parameter = values[i];
        const auto found = std::find_if(descriptors.begin(), descriptors.end(),
            [&](const auto& descriptor) { return descriptor.id == parameter.id; });
        if (found == descriptors.end() || !std::isfinite(parameter.value) ||
            parameter.value < found->minimum || parameter.value > found->maximum ||
            std::any_of(values.begin(), values.begin() + i,
                [&](const auto& prior) { return prior.id == parameter.id; })) {
            return Status::InvalidArgument;
        }
    }
    return Status::Ok;
}

bool AudioProcessor::matches(const AudioFormat& format, BufferLayout layout) const noexcept {
    return format_ && same_format(*format_, format) && layout == layout_;
}

Status AudioProcessor::prepare(const AudioFormat& format, BufferLayout layout,
    std::size_t max_frames, const std::vector<ParameterValue>& parameters) noexcept {
    if (state_ != ProcessorState::Created) {
        return Status::InvalidArgument;
    }
    state_ = ProcessorState::Failed;
    const Status valid = format.validate();
    if (valid != Status::Ok) {
        return valid;
    }
    const auto& cap = capabilities();
    if (cap.id.empty() || cap.name.empty() || cap.representations.empty() ||
        cap.layouts.empty() || cap.min_channels == 0 || cap.min_channels > cap.max_channels ||
        cap.min_sample_rate == 0 || cap.min_sample_rate > cap.max_sample_rate ||
        cap.min_block_frames == 0 || cap.min_block_frames > cap.max_block_frames ||
        (cap.frame_behavior != FrameBehavior::SameAsInput &&
            cap.frame_behavior != FrameBehavior::Variable) ||
        (cap.aliasing != Aliasing::None && cap.aliasing != Aliasing::Exact) ||
        cap.required_alignment != 1 || cap.concurrent_calls) {
        return Status::InvalidArgument;
    }
    for (std::size_t i = 0; i < cap.parameters.size(); ++i) {
        const auto& descriptor = cap.parameters[i];
        if (descriptor.id.empty() || !std::isfinite(descriptor.minimum) ||
            !std::isfinite(descriptor.maximum) || !std::isfinite(descriptor.default_value) ||
            descriptor.minimum > descriptor.maximum ||
            descriptor.mutable_between_blocks ||
            descriptor.default_value < descriptor.minimum ||
            descriptor.default_value > descriptor.maximum ||
            std::any_of(cap.parameters.begin(), cap.parameters.begin() + i,
                [&](const auto& prior) { return prior.id == descriptor.id; })) {
            return Status::InvalidArgument;
        }
    }
    if (max_frames == 0 || max_frames < cap.min_block_frames ||
        max_frames > cap.max_block_frames) {
        return Status::InvalidArgument;
    }
    if ((layout != BufferLayout::Interleaved && layout != BufferLayout::Planar) ||
        format.channel_count < cap.min_channels || format.channel_count > cap.max_channels ||
        format.sample_rate_hz < cap.min_sample_rate || format.sample_rate_hz > cap.max_sample_rate ||
        std::find(cap.representations.begin(), cap.representations.end(), format.representation) ==
            cap.representations.end() ||
        std::find(cap.layouts.begin(), cap.layouts.end(), layout) == cap.layouts.end()) {
        return Status::UnsupportedFormat;
    }
    if (validate_parameters(cap.parameters, parameters) != Status::Ok) {
        return Status::InvalidArgument;
    }
    try {
        std::vector<ParameterValue> resolved;
        resolved.reserve(cap.parameters.size());
        for (const auto& descriptor : cap.parameters) {
            const auto found = std::find_if(parameters.begin(), parameters.end(),
                [&](const auto& value) { return value.id == descriptor.id; });
            resolved.push_back(found == parameters.end()
                ? ParameterValue{descriptor.id, descriptor.default_value} : *found);
        }
        format_ = format;
        layout_ = layout;
        max_frames_ = max_frames;
        const Status status = on_prepare(format, layout, max_frames, resolved);
        if (status == Status::Ok) {
            state_ = ProcessorState::Prepared;
        }
        return status;
    } catch (const std::bad_alloc&) {
        return Status::ResourceExhausted;
    } catch (...) {
        return Status::InternalError;
    }
}

ProcessResult AudioProcessor::process(
    AudioBufferView input, MutableAudioBufferView output) noexcept {
    if (state_ != ProcessorState::Prepared && state_ != ProcessorState::Processing) {
        return {Status::InvalidArgument, 0};
    }
    const auto& cap = capabilities();
    if (!matches(input.format(), input.layout()) || !matches(output.format(), output.layout()) ||
        input.frame_count() < cap.min_block_frames || input.frame_count() > max_frames_ ||
        output.capacity_frames() == 0 ||
        (cap.frame_behavior == FrameBehavior::SameAsInput &&
            output.capacity_frames() < input.frame_count()) ||
        output.capacity_frames() > max_frames_ ||
        (input.overlaps(output) &&
            (cap.aliasing != Aliasing::Exact || !input.same_range(output)))) {
        return {Status::InvalidArgument, 0};
    }
    const ProcessResult result = on_process(input, output);
    if (result.status != Status::Ok) {
        state_ = ProcessorState::Failed;
        return {result.status, 0};
    }
    if (result.frames > output.capacity_frames() ||
        (cap.frame_behavior == FrameBehavior::SameAsInput &&
            result.frames != input.frame_count())) {
        state_ = ProcessorState::Failed;
        return {Status::InternalError, 0};
    }
    state_ = ProcessorState::Processing;
    return result;
}

DrainResult AudioProcessor::drain(MutableAudioBufferView output) noexcept {
    if (state_ != ProcessorState::Prepared && state_ != ProcessorState::Processing &&
        state_ != ProcessorState::Draining) {
        return {Status::InvalidArgument, 0, false};
    }
    if (!matches(output.format(), output.layout()) ||
        output.capacity_frames() == 0 || output.capacity_frames() > max_frames_) {
        return {Status::InvalidArgument, 0, false};
    }
    const DrainResult result = on_drain(output);
    if (result.status != Status::Ok) {
        state_ = ProcessorState::Failed;
        return {result.status, 0, false};
    }
    if (result.frames > output.capacity_frames() ||
        (!capabilities().has_tail && result.frames != 0)) {
        state_ = ProcessorState::Failed;
        return {Status::InternalError, 0, false};
    }
    state_ = result.complete ? ProcessorState::Completed : ProcessorState::Draining;
    return result;
}

Status AudioProcessor::reset() noexcept {
    if (state_ != ProcessorState::Completed || !capabilities().supports_reset) {
        return Status::InvalidArgument;
    }
    const Status status = on_reset();
    state_ = status == Status::Ok ? ProcessorState::Prepared : ProcessorState::Failed;
    return status;
}

Status AudioProcessor::cancel() noexcept {
    if (state_ != ProcessorState::Prepared && state_ != ProcessorState::Processing &&
        state_ != ProcessorState::Draining) {
        return Status::InvalidArgument;
    }
    state_ = ProcessorState::Cancelled;
    return Status::Ok;
}

}
