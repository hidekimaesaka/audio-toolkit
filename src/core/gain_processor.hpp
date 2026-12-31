#ifndef AUDIO_TOOLKIT_CORE_GAIN_PROCESSOR_HPP
#define AUDIO_TOOLKIT_CORE_GAIN_PROCESSOR_HPP

#include "core/audio_processor.hpp"

namespace audio_toolkit {

// Descriptor construction does not instantiate a processor.
[[nodiscard]] ProcessorCapabilities gain_capabilities();

// Float32 gain, with a fixed linear_gain in [0, 16] per preparation.
class GainProcessor final : public AudioProcessor {
public:
    [[nodiscard]] const ProcessorCapabilities& capabilities() const noexcept override;

private:
    [[nodiscard]] Status on_prepare(const AudioFormat&, BufferLayout, std::size_t,
        const std::vector<ParameterValue>&) noexcept override;
    [[nodiscard]] ProcessResult on_process(AudioBufferView, MutableAudioBufferView) noexcept override;
    [[nodiscard]] DrainResult on_drain(MutableAudioBufferView) noexcept override;
    [[nodiscard]] Status on_reset() noexcept override;

    double gain_ = 1.0;
    const ProcessorCapabilities capabilities_ = gain_capabilities();
};

}

#endif
