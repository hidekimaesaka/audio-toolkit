#include "core/io/audio_io.hpp"

#include <cstdint>
#include <iostream>

int main(int argc, char* argv[]) {
    using audio_toolkit::Status;
    using audio_toolkit::to_string;
    if (argc != 2) {
        std::cerr << "Usage: read_wav input.wav\n";
        return 1;
    }
    auto input = audio_toolkit::open_wav_decoder(argv[1]);
    if (input.status != Status::Ok) {
        std::cerr << "Could not open WAV: " << to_string(input.status) << '\n';
        return 1;
    }
    const auto& format = input.source->format();
    std::cout << format.sample_rate_hz << " Hz, " << format.channel_count << " channels, "
              << to_string(format.representation) << "; total frames: "
              << *input.source->total_frames() << '\n';
    std::uint64_t frames_read = 0;
    for (;;) {
        const auto block = input.source->read(1024);
        if (block.status == Status::EndOfStream) {
            break;
        }
        if (block.status != Status::Ok) {
            std::cerr << "Read failed: " << to_string(block.status) << '\n';
            return 1;
        }
        std::cout << "Block: " << block.buffer->frame_count() << " frames\n";
        frames_read += block.buffer->frame_count();
    }
    std::cout << "Read " << frames_read << " frames\n";
    const auto close_status = input.source->close();
    if (close_status != Status::Ok) {
        std::cerr << "Close failed: " << to_string(close_status) << '\n';
        return 1;
    }
}
