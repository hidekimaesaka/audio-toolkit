#ifndef AUDIO_TOOLKIT_CORE_AUDIO_PROCESSOR_HPP
#define AUDIO_TOOLKIT_CORE_AUDIO_PROCESSOR_HPP

#include "core/audio_buffer.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace audio_toolkit {

enum class ProcessorState {
    Created,
    Prepared,
    Processing,
    Draining,
    Completed,
    Failed,
    Cancelled,
};

enum class FrameBehavior { SameAsInput, Variable };
enum class Aliasing { None, Exact };

struct ParameterDescriptor {
    // The initial parameter type is a finite double; bounds are inclusive.
    std::string id;
    std::string units;
    double minimum;
    double maximum;
    double default_value;
    bool mutable_between_blocks = false;
    // Optional human-readable label. All current parameter values are doubles.
    std::string display_name;
};

struct ParameterValue {
    std::string id;
    double value;
};

// Shared by discovery and preparation so validation cannot diverge.
[[nodiscard]] Status validate_parameters(const std::vector<ParameterDescriptor>& descriptors,
    const std::vector<ParameterValue>& values) noexcept;

struct ProcessorCapabilities {
    std::string id;
    std::string name;
    std::vector<SampleRepresentation> representations;
    std::vector<BufferLayout> layouts;
    std::uint32_t min_channels = 1;
    std::uint32_t max_channels = 1;
    std::uint32_t min_sample_rate = 1;
    std::uint32_t max_sample_rate = UINT32_MAX;
    std::size_t min_block_frames = 1;
    std::size_t max_block_frames = 1;
    FrameBehavior frame_behavior = FrameBehavior::SameAsInput;
    Aliasing aliasing = Aliasing::None;
    // The initial interface accepts only alignment 1 (no extra requirement).
    std::size_t required_alignment = 1;
    bool uses_internal_buffering = false;
    bool stateful = false;
    bool has_tail = false;
    bool supports_reset = false;
    bool concurrent_instances = false;
    bool concurrent_calls = false;
    std::vector<ParameterDescriptor> parameters;
};

struct ProcessResult {
    Status status;
    std::size_t frames;
};

struct DrainResult {
    Status status;
    std::size_t frames;
    bool complete;
};

// An internal interface. Calls on one instance must be serialized and
// borrowed buffer views are valid only until the method returns.
class AudioProcessor {
public:
    virtual ~AudioProcessor() noexcept = default;
    AudioProcessor(const AudioProcessor&) = delete;
    AudioProcessor& operator=(const AudioProcessor&) = delete;

    [[nodiscard]] virtual const ProcessorCapabilities& capabilities() const noexcept = 0;
    [[nodiscard]] ProcessorState state() const noexcept { return state_; }
    // Missing parameters are passed to on_prepare with their defaults.
    // Runtime parameter updates are not yet supported.
    [[nodiscard]] Status prepare(const AudioFormat& format, BufferLayout layout,
        std::size_t max_frames, const std::vector<ParameterValue>& parameters) noexcept;
    [[nodiscard]] ProcessResult process(AudioBufferView input, MutableAudioBufferView output) noexcept;
    [[nodiscard]] DrainResult drain(MutableAudioBufferView output) noexcept;
    [[nodiscard]] Status reset() noexcept;
    [[nodiscard]] Status cancel() noexcept;

protected:
    AudioProcessor() = default;
    [[nodiscard]] virtual Status on_prepare(const AudioFormat&, BufferLayout, std::size_t,
        const std::vector<ParameterValue>&) noexcept = 0;
    [[nodiscard]] virtual ProcessResult on_process(
        AudioBufferView, MutableAudioBufferView) noexcept = 0;
    [[nodiscard]] virtual DrainResult on_drain(MutableAudioBufferView) noexcept = 0;
    [[nodiscard]] virtual Status on_reset() noexcept = 0;

private:
    [[nodiscard]] bool matches(const AudioFormat& format, BufferLayout layout) const noexcept;
    ProcessorState state_ = ProcessorState::Created;
    std::optional<AudioFormat> format_;
    BufferLayout layout_ = BufferLayout::Interleaved;
    std::size_t max_frames_ = 0;
};

}

#endif
