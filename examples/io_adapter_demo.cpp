#include "core/io/audio_io.hpp"

#include <iostream>

int main(int argc, char* argv[]) {
    using audio_toolkit::Status;
    using audio_toolkit::to_string;

    if (argc != 2) {
        std::cerr << "Usage: io_adapter_demo input.wav\n";
        return 1;
    }

    auto input = audio_toolkit::open_audio_decoder(argv[1]);
    if (input.status != Status::Ok) {
        std::cerr << "Could not open input: " << to_string(input.status) << '\n';
        return 1;
    }

    const auto& format = input.source->format();
    std::cout << "Decoded format: " << format.sample_rate_hz << " Hz, "
              << format.channel_count << " channel(s), " << to_string(format.representation) << '\n';

    const auto block = input.source->read(1024);
    if (block.status == Status::EndOfStream) {
        std::cout << "No frames available\n";
    } else if (block.status != Status::Ok) {
        std::cerr << "Could not read block: " << to_string(block.status) << '\n';
        return 1;
    } else {
        std::cout << "Read " << block.buffer->frame_count() << " frame(s)\n";
    }

    const Status close_status = input.source->close();
    if (close_status != Status::Ok) {
        std::cerr << "Could not close input: " << to_string(close_status) << '\n';
        return 1;
    }
}
