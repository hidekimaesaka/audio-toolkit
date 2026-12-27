#include "core/audio_format.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

namespace audio_toolkit {
namespace {

TEST(AudioFormat, AcceptsMonoWithoutInferredChannelMap)
{
    const AudioFormat format{44100, 1, SampleRepresentation::Float32, std::nullopt};

    EXPECT_EQ(format.validate(), Status::Ok);
    EXPECT_FALSE(format.channel_map.has_value());
}

TEST(AudioFormat, AcceptsExplicitStereoMap)
{
    const AudioFormat format{
        48000,
        2,
        SampleRepresentation::Signed16,
        std::vector<ChannelId>{ChannelId::FrontLeft, ChannelId::FrontRight},
    };

    EXPECT_EQ(format.validate(), Status::Ok);
}

TEST(AudioFormat, RejectsZeroSampleRateAndChannelCount)
{
    EXPECT_EQ((AudioFormat{0, 1, SampleRepresentation::Float32, std::nullopt}).validate(),
        Status::InvalidArgument);
    EXPECT_EQ((AudioFormat{48000, 0, SampleRepresentation::Float32, std::nullopt}).validate(),
        Status::InvalidArgument);
}

TEST(AudioFormat, RejectsMapLengthMismatch)
{
    const AudioFormat format{
        48000,
        2,
        SampleRepresentation::Float32,
        std::vector<ChannelId>{ChannelId::FrontLeft},
    };

    EXPECT_EQ(format.validate(), Status::InvalidArgument);
}

TEST(AudioFormat, RejectsDuplicateAndInvalidChannelIdentifiers)
{
    const AudioFormat duplicate{
        48000,
        2,
        SampleRepresentation::Float32,
        std::vector<ChannelId>{ChannelId::FrontLeft, ChannelId::FrontLeft},
    };
    const AudioFormat invalid{
        48000,
        1,
        SampleRepresentation::Float32,
        std::vector<ChannelId>{ChannelId::Unknown},
    };

    EXPECT_EQ(duplicate.validate(), Status::InvalidArgument);
    EXPECT_EQ(invalid.validate(), Status::InvalidArgument);
}

TEST(AudioFormat, RejectsUnsupportedRepresentation)
{
    const auto unsupported = static_cast<SampleRepresentation>(99);
    const AudioFormat format{48000, 2, unsupported, std::nullopt};

    EXPECT_EQ(format.validate(), Status::UnsupportedFormat);
}

TEST(AudioFormat, AcceptsMaximumRepresentableRequiredFields)
{
    const AudioFormat format{
        UINT32_MAX,
        UINT32_MAX,
        SampleRepresentation::Signed32,
        std::nullopt,
    };

    EXPECT_EQ(format.validate(), Status::Ok);
}

}
}
