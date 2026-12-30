#include "core/audio_processor.hpp"

#include <iostream>
#include <vector>

namespace {

class CopyProcessor final : public audio_toolkit::AudioProcessor {
public:
    const audio_toolkit::ProcessorCapabilities& capabilities() const noexcept override {
        return capabilities_;
    }

private:
    audio_toolkit::Status on_prepare(const audio_toolkit::AudioFormat&,
        audio_toolkit::BufferLayout, std::size_t,
        const std::vector<audio_toolkit::ParameterValue>&) noexcept override {
        return audio_toolkit::Status::Ok;
    }
    audio_toolkit::ProcessResult on_process(audio_toolkit::AudioBufferView input,
        audio_toolkit::MutableAudioBufferView output) noexcept override {
        const float* source = input.channel_data<float>(0);
        float* destination = output.channel_data<float>(0);
        for (std::size_t frame = 0; frame < input.frame_count(); ++frame) {
            destination[frame] = source[frame];
        }
        return {audio_toolkit::Status::Ok, input.frame_count()};
    }
    audio_toolkit::DrainResult on_drain(audio_toolkit::MutableAudioBufferView) noexcept override {
        return {audio_toolkit::Status::Ok, 0, true};
    }
    audio_toolkit::Status on_reset() noexcept override {
        return audio_toolkit::Status::Ok;
    }

    const audio_toolkit::ProcessorCapabilities capabilities_{
        .id = "example_copy",
        .name = "Example copy",
        .representations = {audio_toolkit::SampleRepresentation::Float32},
        .layouts = {audio_toolkit::BufferLayout::Interleaved},
        .min_channels = 1,
        .max_channels = 1,
        .min_block_frames = 1,
        .max_block_frames = 1024,
    };
};

}

int main() {
    using namespace audio_toolkit;
    const AudioFormat format{48000, 1, SampleRepresentation::Float32, std::nullopt};
    auto input = AudioBuffer::create(format, BufferLayout::Interleaved, 4, 4);
    auto output = AudioBuffer::create(format, BufferLayout::Interleaved, 0, 4);
    if (!input.buffer || !output.buffer) {
        std::cerr << "Could not allocate buffers\n";
        return 1;
    }
    CopyProcessor processor;
    const auto invalid = processor.process(input.buffer->view(), output.buffer->mutable_view());
    std::cout << "Process before prepare: " << to_string(invalid.status) << '\n';
    if (invalid.status != Status::InvalidArgument ||
        processor.prepare(format, BufferLayout::Interleaved, 4, {}) != Status::Ok) {
        std::cerr << "Unexpected lifecycle result\n";
        return 1;
    }
    const auto processed = processor.process(input.buffer->view(), output.buffer->mutable_view());
    if (processed.status != Status::Ok) {
        std::cerr << "Processing failed: " << to_string(processed.status) << '\n';
        return 1;
    }
    const auto drained = processor.drain(output.buffer->mutable_view());
    if (drained.status != Status::Ok || !drained.complete) {
        std::cerr << "Drain failed\n";
        return 1;
    }
    std::cout << "Processed " << processed.frames << " frames; drain complete\n";
}
