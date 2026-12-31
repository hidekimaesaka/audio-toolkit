#include "core/gain_processor.hpp"

#include <cmath>
#include <limits>

namespace audio_toolkit {

const ProcessorCapabilities& GainProcessor::capabilities() const noexcept {
    return capabilities_;
}

Status GainProcessor::on_prepare(const AudioFormat&, BufferLayout, std::size_t,
    const std::vector<ParameterValue>& parameters) noexcept {
    gain_ = parameters[0].value;
    return Status::Ok;
}

ProcessResult GainProcessor::on_process(
    AudioBufferView input, MutableAudioBufferView output) noexcept {
    constexpr double max = std::numeric_limits<float>::max();
    for (std::size_t channel = 0; channel < input.format().channel_count; ++channel) {
        const float* source = input.channel_data<float>(channel);
        float* destination = output.channel_data<float>(channel);
        for (std::size_t frame = 0; frame < input.frame_count(); ++frame) {
            const double value = static_cast<double>(source[frame * input.frame_stride()]) * gain_;
            destination[frame * output.frame_stride()] =
                value > max ? std::numeric_limits<float>::infinity() :
                value < -max ? -std::numeric_limits<float>::infinity() :
                static_cast<float>(value);
        }
    }
    return {Status::Ok, input.frame_count()};
}

DrainResult GainProcessor::on_drain(MutableAudioBufferView) noexcept {
    return {Status::Ok, 0, true};
}

Status GainProcessor::on_reset() noexcept {
    return Status::Ok;
}

}
