#include "core/io/audio_io.hpp"

#if defined(miniaudio_h) || defined(MINIAUDIO_IMPLEMENTATION)
#error "Core I/O interfaces must not include the miniaudio implementation or declarations"
#endif

#include <array>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <system_error>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

// Two 48 kHz stereo PCM frames: (16384, -16384), (8192, -8192).
constexpr std::array<unsigned char, 52> stereo_wav{
    'R', 'I', 'F', 'F', 44, 0, 0, 0, 'W', 'A', 'V', 'E',
    'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0,
    0x80, 0xbb, 0, 0, 0, 0xee, 2, 0, 4, 0, 16, 0,
    'd', 'a', 't', 'a', 8, 0, 0, 0, 0, 0x40, 0, 0xc0, 0, 0x20, 0, 0xe0,
};

class IoAdapterTest : public testing::Test {
protected:
    void SetUp() override {
        const auto temp = std::filesystem::temp_directory_path();
        std::random_device random;
        const auto directory = temp / ("audio-toolkit-io-" + std::to_string(random()));
        ASSERT_TRUE(std::filesystem::create_directory(directory));
        directory_ = directory;
    }

    void TearDown() override {
        if (!directory_.empty()) {
            std::error_code error;
            std::filesystem::remove_all(directory_, error);
            EXPECT_FALSE(error) << error.message();
        }
    }

    void write_wav(const std::filesystem::path& path) {
        std::ofstream output(path, std::ios::binary);
        output.write(reinterpret_cast<const char*>(stereo_wav.data()), stereo_wav.size());
        output.close();
        ASSERT_TRUE(output);
    }

    std::filesystem::path directory_;
};

TEST_F(IoAdapterTest, PullsAFloatBlockAndReportsEndOfStream) {
    const auto path = directory_ / "stereo.wav";
    ASSERT_NO_FATAL_FAILURE(write_wav(path));
    auto result = open_audio_decoder(path);
    ASSERT_EQ(result.status, Status::Ok);
    ASSERT_TRUE(result.source);

    const auto& format = result.source->format();
    EXPECT_EQ(format.sample_rate_hz, 48000u);
    EXPECT_EQ(format.channel_count, 2u);
    EXPECT_EQ(format.representation, SampleRepresentation::Float32);
    EXPECT_FALSE(format.channel_map);

    EXPECT_EQ(result.source->read(0).status, Status::InvalidArgument);
    const auto block = result.source->read(8);
    ASSERT_EQ(block.status, Status::Ok);
    ASSERT_TRUE(block.buffer);
    const auto view = block.buffer->view();
    ASSERT_EQ(view.frame_count(), 2u);
    EXPECT_EQ(view.layout(), BufferLayout::Interleaved);
    const float* left = view.channel_data<float>(0);
    const float* right = view.channel_data<float>(1);
    ASSERT_NE(left, nullptr);
    ASSERT_NE(right, nullptr);
    EXPECT_FLOAT_EQ(left[0], 0.5f);
    EXPECT_FLOAT_EQ(right[0], -0.5f);
    EXPECT_FLOAT_EQ(left[view.frame_stride()], 0.25f);
    EXPECT_FLOAT_EQ(right[view.frame_stride()], -0.25f);

    const auto end = result.source->read(8);
    EXPECT_EQ(end.status, Status::EndOfStream);
    EXPECT_FALSE(end.buffer);
    EXPECT_EQ(result.source->read(8).status, Status::EndOfStream);
}

TEST_F(IoAdapterTest, ClosesExplicitlyAndOnDestruction) {
    const auto path = directory_ / "stereo.wav";
    ASSERT_NO_FATAL_FAILURE(write_wav(path));
    auto explicit_close = open_audio_decoder(path);
    ASSERT_TRUE(explicit_close.source);
    EXPECT_EQ(explicit_close.source->close(), Status::Ok);
    EXPECT_EQ(explicit_close.source->close(), Status::Ok);
    EXPECT_EQ(explicit_close.source->read(1).status, Status::InvalidArgument);
    EXPECT_TRUE(std::filesystem::remove(path));

    ASSERT_NO_FATAL_FAILURE(write_wav(path));
    {
        const auto implicit_close = open_audio_decoder(path);
        ASSERT_TRUE(implicit_close.source);
    }
    EXPECT_TRUE(std::filesystem::remove(path));
}

TEST_F(IoAdapterTest, ReturnsMappedErrorsAndReleasesFailedOpens) {
    const auto empty_path = open_audio_decoder({});
    EXPECT_EQ(empty_path.status, Status::InvalidArgument);
    EXPECT_FALSE(empty_path.source);

    const auto missing_path = open_audio_decoder(directory_ / "missing.wav");
    EXPECT_EQ(missing_path.status, Status::IoError);
    EXPECT_FALSE(missing_path.source);

    const auto invalid_file = directory_ / "invalid.wav";
    {
        std::ofstream output(invalid_file, std::ios::binary);
        output << "not audio";
        ASSERT_TRUE(output);
    }
    const auto invalid = open_audio_decoder(invalid_file);
    EXPECT_EQ(invalid.status, Status::InvalidArgument);
    EXPECT_FALSE(invalid.source);
    EXPECT_TRUE(std::filesystem::remove(invalid_file));
}

}
}
