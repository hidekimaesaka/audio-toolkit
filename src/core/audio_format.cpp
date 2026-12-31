#include "core/audio_format.hpp"

#include <algorithm>
#include <cstddef>

namespace audio_toolkit {

namespace {

bool is_valid_channel(ChannelId channel) noexcept
{
    switch (channel) {
    case ChannelId::FrontLeft:
    case ChannelId::FrontRight:
    case ChannelId::FrontCenter:
    case ChannelId::LowFrequency:
    case ChannelId::BackLeft:
    case ChannelId::BackRight:
    case ChannelId::SideLeft:
    case ChannelId::SideRight:
        return true;
    case ChannelId::Unknown:
        return false;
    }
    return false;
}

}

Status AudioFormat::validate() const noexcept
{
    if (sample_rate_hz == 0 || channel_count == 0) {
        return Status::InvalidArgument;
    }

    switch (representation) {
    case SampleRepresentation::Float32:
    case SampleRepresentation::Signed16:
    case SampleRepresentation::Signed32:
        break;
    default:
        return Status::UnsupportedFormat;
    }

    if (!channel_map.has_value()) {
        return Status::Ok;
    }

    if (channel_map->size() != channel_count) {
        return Status::InvalidArgument;
    }

    for (std::size_t index = 0; index < channel_map->size(); ++index) {
        const ChannelId channel = (*channel_map)[index];
        if (!is_valid_channel(channel) ||
            std::find(channel_map->begin(), channel_map->begin() + index, channel) !=
                channel_map->begin() + index) {
            return Status::InvalidArgument;
        }
    }

    return Status::Ok;
}

const char* to_string(SampleRepresentation representation) noexcept
{
    switch (representation) {
    case SampleRepresentation::Float32:
        return "32-bit float";
    case SampleRepresentation::Signed16:
        return "16-bit signed integer";
    case SampleRepresentation::Signed32:
        return "32-bit signed integer";
    }
    return "unsupported";
}

const char* to_string(ChannelId channel) noexcept
{
    switch (channel) {
    case ChannelId::Unknown:
        return "unknown";
    case ChannelId::FrontLeft:
        return "front left";
    case ChannelId::FrontRight:
        return "front right";
    case ChannelId::FrontCenter:
        return "front center";
    case ChannelId::LowFrequency:
        return "low frequency";
    case ChannelId::BackLeft:
        return "back left";
    case ChannelId::BackRight:
        return "back right";
    case ChannelId::SideLeft:
        return "side left";
    case ChannelId::SideRight:
        return "side right";
    }
    return "invalid";
}

const char* to_string(Status status) noexcept
{
    switch (status) {
    case Status::Ok:
        return "ok";
    case Status::InvalidArgument:
        return "invalid argument";
    case Status::UnsupportedFormat:
        return "unsupported format";
    case Status::ResourceExhausted:
        return "resource exhausted";
    case Status::IoError:
        return "I/O error";
    case Status::EndOfStream:
        return "end of stream";
    case Status::InternalError:
        return "internal error";
    case Status::Cancelled:
        return "cancelled";
    case Status::UnknownEffect:
        return "unknown effect";
    }
    return "unknown status";
}

}
