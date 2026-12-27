#include "core/audio_format.hpp"

#include <iostream>
#include <optional>
#include <vector>

namespace {

void print_format(const char* name, const audio_toolkit::AudioFormat& format)
{
    std::cout << name << ": " << format.sample_rate_hz << " Hz, "
              << format.channel_count << " channel(s), "
              << audio_toolkit::to_string(format.representation) << ", map ";

    if (!format.channel_map.has_value()) {
        std::cout << "absent";
    } else {
        for (std::size_t index = 0; index < format.channel_map->size(); ++index) {
            if (index != 0) {
                std::cout << ", ";
            }
            std::cout << audio_toolkit::to_string((*format.channel_map)[index]);
        }
    }
    std::cout << '\n';
}

}

int main()
{
    using audio_toolkit::AudioFormat;
    using audio_toolkit::ChannelId;
    using audio_toolkit::SampleRepresentation;

    const AudioFormat mono{44100, 1, SampleRepresentation::Float32, std::nullopt};
    const AudioFormat stereo{
        48000,
        2,
        SampleRepresentation::Signed16,
        std::vector<ChannelId>{ChannelId::FrontLeft, ChannelId::FrontRight},
    };
    const AudioFormat invalid{0, 2, SampleRepresentation::Float32, std::nullopt};

    print_format("Mono", mono);
    print_format("Stereo", stereo);

    const audio_toolkit::Status status = invalid.validate();
    if (status == audio_toolkit::Status::Ok) {
        std::cerr << "Invalid format was unexpectedly accepted\n";
        return 1;
    }

    std::cout << "Zero sample rate rejected: " << audio_toolkit::to_string(status) << '\n';
    return 0;
}
