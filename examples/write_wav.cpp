#include "core/io/audio_io.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <numbers>

int main(int argc, char* argv[]) {
    using namespace audio_toolkit;
    if (argc != 2) {
        std::cerr << "Usage: write_wav output.wav\n";
        return 1;
    }
    const AudioFormat format{48000, 1, SampleRepresentation::Float32, std::nullopt};
    auto writer = open_wav_encoder(argv[1], format);
    if (writer.status != Status::Ok) {
        std::cerr << "Open failed: " << to_string(writer.status) << '\n';
        return 1;
    }
    constexpr std::size_t total = 48000;
    constexpr std::size_t block_size = 1024;
    for (std::size_t first = 0; first < total; first += block_size) {
        const std::size_t count = std::min(block_size, total - first);
        auto block = AudioBuffer::create(format, BufferLayout::Interleaved, count, count);
        if (block.status != Status::Ok) {
            std::cerr << "Buffer allocation failed: " << to_string(block.status) << '\n';
            return 1;
        }
        float* samples = block.buffer->mutable_view().channel_data<float>(0);
        for (std::size_t frame = 0; frame < count; ++frame) {
            const double time = static_cast<double>(first + frame) / format.sample_rate_hz;
            samples[frame] = static_cast<float>(0.25 * std::sin(2 * std::numbers::pi * 440 * time));
        }
        const Status status = writer.encoder->write(block.buffer->view());
        if (status != Status::Ok) {
            std::cerr << "Write failed: " << to_string(status) << '\n';
            return 1;
        }
    }
    const Status status = writer.encoder->close();
    if (status != Status::Ok) {
        std::cerr << "Finalization failed: " << to_string(status) << '\n';
        return 1;
    }
    std::cout << "Wrote " << total << " frames at " << format.sample_rate_hz
              << " Hz, mono, Float32\n";
}
