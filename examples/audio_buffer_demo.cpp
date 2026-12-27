#include "core/audio_buffer.hpp"

#include <cstddef>
#include <iostream>
#include <optional>

int main() {
    using audio_toolkit::AudioBuffer;
    using audio_toolkit::AudioFormat;
    using audio_toolkit::BufferLayout;
    using audio_toolkit::SampleRepresentation;
    using audio_toolkit::Status;

    const AudioFormat stereo{48000, 2, SampleRepresentation::Float32, std::nullopt};
    const auto layout = BufferLayout::Interleaved;
    auto result = AudioBuffer::create(stereo, layout, 3, 3);
    if (!result.buffer) {
        std::cerr << "Could not allocate buffer: " << audio_toolkit::to_string(result.status) << '\n';
        return 1;
    }

    {
        const auto view = result.buffer->mutable_view();
        float* left = view.channel_data<float>(0);
        float* right = view.channel_data<float>(1);
        const std::size_t stride = view.frame_stride();

        std::cout << "Frame stride: " << stride << " scalar(s)\n";
        for (std::size_t frame = 0; frame < view.frame_count(); ++frame) {
            const std::size_t offset = frame * stride;
            left[offset] = static_cast<float>(frame + 1) / 4.0f;
            right[offset] = -left[offset];
            std::cout << "Frame " << frame << ": scalar offsets "
                      << (&left[offset] - left) << ", " << (&right[offset] - left)
                      << "; samples " << left[offset] << ", " << right[offset] << '\n';
        }
    }

    const auto view = result.buffer->view();
    const auto [status, slice] = view.slice(1, 2);
    if (status != Status::Ok || !slice) {
        std::cerr << "Could not slice buffer: " << audio_toolkit::to_string(status) << '\n';
        return 1;
    }
    std::cout << "Slice: " << slice->frame_count() << " frames, "
              << slice->format().channel_count << " channels; first left sample "
              << *slice->channel_data<float>(0) << '\n';

    const auto [invalid_status, invalid] = view.slice(2, 2);
    if (invalid_status != Status::InvalidArgument || invalid) {
        std::cerr << "Out-of-range slice was unexpectedly accepted\n";
        return 1;
    }
    std::cout << "Out-of-range slice rejected: " << audio_toolkit::to_string(invalid_status) << '\n';
}
