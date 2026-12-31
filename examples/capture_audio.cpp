#include "core/io/microphone.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string_view>

int main(int argc, char* argv[]) {
    using namespace audio_toolkit;
    if (argc > 3) {
        std::cerr << "Usage: capture_audio [device-index [block-frames]]\n";
        return 1;
    }
    auto parse = [](std::string_view text, std::size_t& out) {
        const auto result = std::from_chars(text.data(), text.data() + text.size(), out);
        return result.ec == std::errc{} && result.ptr == text.data() + text.size();
    };
    std::optional<std::size_t> index;
    std::size_t value = 0;
    if (argc > 1) {
        if (!parse(argv[1], value)) return 1;
        index = value;
    }
    std::size_t block = 1024;
    if (argc > 2 && (!parse(argv[2], block) || block == 0 || block > 65536)) return 1;
    auto catalog = enumerate_capture_devices();
    if (catalog.status != Status::Ok) {
        std::cerr << "Capture enumeration unavailable: " << to_string(catalog.status) << '\n';
        return 0;
    }
    const auto& devices = catalog.catalog->devices();
    for (std::size_t i = 0; i < devices.size(); ++i)
        std::cout << i << ": " << devices[i].name
                  << (devices[i].is_default ? " (default)" : "") << '\n';
    if (devices.empty()) {
        std::cout << "No capture devices available\n";
        return 0;
    }
    auto source = catalog.catalog->open(index, 262144);
    if (source.status != Status::Ok) {
        std::cerr << "Capture unavailable: " << to_string(source.status) << '\n';
        return 1;
    }
    const auto format = source.source->format();
    std::cout << "Capturing: " << format.sample_rate_hz << " Hz, "
              << format.channel_count << " channels, Float32\n";
    const std::uint64_t target = static_cast<std::uint64_t>(format.sample_rate_hz) * 2;
    std::uint64_t frames = 0;
    while (frames < target) {
        auto result = source.source->read(static_cast<std::size_t>(
            std::min<std::uint64_t>(block, target - frames)));
        if (result.status != Status::Ok) {
            std::cerr << "Capture stopped: " << to_string(result.status) << '\n';
            (void)source.source->close();
            return 1;
        }
        frames += result.buffer->frame_count();
    }
    (void)source.source->close();
    std::cout << "Captured " << frames << " frames\n";
}
