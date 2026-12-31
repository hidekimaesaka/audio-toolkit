#ifndef AUDIO_TOOLKIT_CORE_AUDIO_FORMAT_HPP
#define AUDIO_TOOLKIT_CORE_AUDIO_FORMAT_HPP

#include <cstdint>
#include <optional>
#include <vector>

namespace audio_toolkit {

enum class Status {
    Ok,
    InvalidArgument,
    UnsupportedFormat,
    ResourceExhausted,
    IoError,
    EndOfStream,
    InternalError,
    Cancelled,
    UnknownEffect,
};

enum class SampleRepresentation {
    Float32,
    Signed16,
    Signed32,
};

enum class ChannelId {
    Unknown,
    FrontLeft,
    FrontRight,
    FrontCenter,
    LowFrequency,
    BackLeft,
    BackRight,
    SideLeft,
    SideRight,
};

struct AudioFormat {
    std::uint32_t sample_rate_hz = 0;
    std::uint32_t channel_count = 0;
    SampleRepresentation representation = SampleRepresentation::Float32;
    std::optional<std::vector<ChannelId>> channel_map;

    [[nodiscard]] Status validate() const noexcept;
};

[[nodiscard]] const char* to_string(SampleRepresentation representation) noexcept;
[[nodiscard]] const char* to_string(ChannelId channel) noexcept;
[[nodiscard]] const char* to_string(Status status) noexcept;

}

#endif
