#include "core/processing_pipeline.hpp"

#include <filesystem>
#include <iostream>
#include <memory>
#include <system_error>
#include <utility>
#include <vector>

namespace {

class CopyProcessor final : public audio_toolkit::AudioProcessor {
public:
    const audio_toolkit::ProcessorCapabilities& capabilities() const noexcept override {
        return cap_;
    }
private:
    audio_toolkit::Status on_prepare(const audio_toolkit::AudioFormat&,
        audio_toolkit::BufferLayout, std::size_t,
        const std::vector<audio_toolkit::ParameterValue>&) noexcept override {
        return audio_toolkit::Status::Ok;
    }
    audio_toolkit::ProcessResult on_process(audio_toolkit::AudioBufferView input,
        audio_toolkit::MutableAudioBufferView output) noexcept override {
        for (std::size_t channel = 0; channel < input.format().channel_count; ++channel) {
            const float* source = input.channel_data<float>(channel);
            float* destination = output.channel_data<float>(channel);
            for (std::size_t frame = 0; frame < input.frame_count(); ++frame) {
                destination[frame * output.frame_stride()] = source[frame * input.frame_stride()];
            }
        }
        return {audio_toolkit::Status::Ok, input.frame_count()};
    }
    audio_toolkit::DrainResult on_drain(audio_toolkit::MutableAudioBufferView) noexcept override {
        return {audio_toolkit::Status::Ok, 0, true};
    }
    audio_toolkit::Status on_reset() noexcept override {
        return audio_toolkit::Status::InvalidArgument;
    }
    const audio_toolkit::ProcessorCapabilities cap_{
        .id = "example_copy",
        .name = "Copy samples",
        .representations = {audio_toolkit::SampleRepresentation::Float32},
        .layouts = {audio_toolkit::BufferLayout::Interleaved},
        .min_channels = 1,
        .max_channels = 8,
        .min_block_frames = 1,
        .max_block_frames = 1024,
    };
};

}

int main(int argc, char* argv[]) {
    using namespace audio_toolkit;
    if (argc != 3) {
        std::cerr << "Usage: pipeline_demo input.wav output.wav\n";
        return 1;
    }
    const std::filesystem::path input_path = argv[1];
    const std::filesystem::path output_path = argv[2];
    std::error_code error;
    const bool same_existing_file = std::filesystem::equivalent(input_path, output_path, error);
    if (!error && same_existing_file) {
        std::cerr << "Input and output must be different files\n";
        return 1;
    }
    auto source = open_wav_decoder(input_path);
    if (source.status != Status::Ok) {
        std::cerr << "Open input failed: " << to_string(source.status) << '\n';
        return 1;
    }
    const AudioFormat format = source.source->format();
    std::vector<PipelineStage> stages;
    stages.push_back({std::make_unique<CopyProcessor>(), {}});
    const auto result = run_pipeline(std::move(source.source), std::move(stages),
        [output_path, format] { return open_wav_encoder(output_path, format); }, 1024);
    if (result.status != Status::Ok) {
        std::cerr << "Pipeline failed: " << to_string(result.status)
                  << "; discard any partial output\n";
        return 1;
    }
    std::cout << "Processed " << result.input_blocks << " input blocks and "
              << result.drain_blocks << " drain blocks\n";
}
