#include "core/gain_processor.hpp"
#include "core/processing_pipeline.hpp"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <system_error>
#include <utility>
#include <vector>

int main(int argc, char* argv[]) {
    using namespace audio_toolkit;
    if (argc != 4) {
        std::cerr << "Usage: full_processing_flow input.wav linear_gain output.wav\n";
        return 1;
    }
    char* end = nullptr;
    errno = 0;
    const double gain = std::strtod(argv[2], &end);
    if (end == argv[2] || *end != '\0' || errno == ERANGE ||
        !std::isfinite(gain) || gain < 0 || gain > 16) {
        std::cerr << "Gain must be a finite number in [0, 16]\n";
        return 1;
    }
    const std::filesystem::path input_path = argv[1];
    const std::filesystem::path output_path = argv[3];
    std::error_code error;
    if (std::filesystem::equivalent(input_path, output_path, error) && !error) {
        std::cerr << "Input and output must be different files\n";
        return 1;
    }
    auto source = open_wav_decoder(input_path);
    if (source.status != Status::Ok) {
        std::cerr << "Open input failed: " << to_string(source.status) << '\n';
        return 1;
    }
    const AudioFormat format = source.source->format();
    const auto frames = source.source->total_frames();
    std::vector<PipelineStage> stages;
    stages.push_back({std::make_unique<GainProcessor>(), {{"linear_gain", gain}}});
    const auto result = run_pipeline(std::move(source.source), std::move(stages),
        [output_path, format] { return open_wav_encoder(output_path, format); }, 1024);
    if (result.status != Status::Ok) {
        std::cerr << "Pipeline failed: " << to_string(result.status)
                  << "; discard any partial output\n";
        return 1;
    }
    std::cout << "Processed ";
    if (frames) std::cout << *frames;
    else std::cout << "unknown";
    std::cout << " frames, " << format.sample_rate_hz << " Hz, "
              << format.channel_count << " channels, Float32; "
              << result.input_blocks << " blocks\n";
}
