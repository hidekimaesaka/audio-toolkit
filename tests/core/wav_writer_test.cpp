#include "core/io/audio_io.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

class WavWriterTest : public testing::Test {
protected:
    void SetUp() override {
        directory_ = std::filesystem::temp_directory_path() /
            ("audio-toolkit-writer-" + std::to_string(std::random_device{}()));
        ASSERT_TRUE(std::filesystem::create_directory(directory_));
    }

    void TearDown() override {
        if (!directory_.empty()) {
            std::error_code error;
            std::filesystem::remove_all(directory_, error);
            EXPECT_FALSE(error) << error.message();
        }
    }

    std::filesystem::path path() const { return directory_ / "output.wav"; }
    std::filesystem::path directory_;
};

TEST_F(WavWriterTest, RoundTripsMultipleBlocksAndShortFinalBlock) {
    const AudioFormat format{48000, 2, SampleRepresentation::Float32, std::nullopt};
    auto writer = open_wav_encoder(path(), format);
    ASSERT_EQ(writer.status, Status::Ok);
    ASSERT_TRUE(writer.encoder);
    auto buffer = AudioBuffer::create(format, BufferLayout::Interleaved, 3, 3);
    ASSERT_EQ(buffer.status, Status::Ok);
    auto view = buffer.buffer->mutable_view();
    for (std::size_t frame = 0; frame < 3; ++frame) {
        view.channel_data<float>(0)[frame * view.frame_stride()] = 1.5f;
        view.channel_data<float>(1)[frame * view.frame_stride()] = -0.5f;
    }
    EXPECT_EQ(writer.encoder->write(buffer.buffer->view()), Status::Ok);
    const auto slice = buffer.buffer->view().slice(0, 1);
    ASSERT_TRUE(slice.second);
    EXPECT_EQ(writer.encoder->write(*slice.second), Status::Ok);
    EXPECT_EQ(writer.encoder->close(), Status::Ok);
    EXPECT_EQ(writer.encoder->close(), Status::Ok);
    EXPECT_EQ(writer.encoder->write(buffer.buffer->view()), Status::InvalidArgument);

    std::ifstream file(path(), std::ios::binary);
    const std::vector<unsigned char> bytes{
        std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    ASSERT_EQ(bytes.size(), 56u + 4u * 2u * 4u);
    EXPECT_EQ(bytes[4], 80u); // RIFF size: file size minus eight.
    EXPECT_EQ(std::string(bytes.begin() + 36, bytes.begin() + 40), "fact");
    EXPECT_EQ(bytes[40], 4u);
    EXPECT_EQ(bytes[44], 4u); // Number of frames per channel.
    EXPECT_EQ(std::string(bytes.begin() + 48, bytes.begin() + 52), "data");
    EXPECT_EQ(bytes[52], 32u);

    auto reader = open_wav_decoder(path());
    ASSERT_EQ(reader.status, Status::Ok);
    EXPECT_EQ(reader.source->format().sample_rate_hz, 48000u);
    EXPECT_EQ(reader.source->format().channel_count, 2u);
    EXPECT_EQ(reader.source->total_frames(), 4u);
    auto block = reader.source->read(10);
    ASSERT_EQ(block.status, Status::Ok);
    ASSERT_TRUE(block.buffer);
    const auto decoded = block.buffer->view();
    ASSERT_EQ(decoded.frame_count(), 4u);
    for (std::size_t frame = 0; frame < 4; ++frame) {
        EXPECT_FLOAT_EQ(decoded.channel_data<float>(0)[frame * decoded.frame_stride()], 1.5f);
        EXPECT_FLOAT_EQ(decoded.channel_data<float>(1)[frame * decoded.frame_stride()], -0.5f);
    }
}

TEST_F(WavWriterTest, FinalizesEmptyOutput) {
    const AudioFormat format{44100, 1, SampleRepresentation::Float32, std::nullopt};
    auto writer = open_wav_encoder(path(), format);
    ASSERT_EQ(writer.status, Status::Ok);
    EXPECT_EQ(writer.encoder->close(), Status::Ok);
    auto reader = open_wav_decoder(path());
    ASSERT_EQ(reader.status, Status::Ok);
    EXPECT_EQ(reader.source->total_frames(), 0u);
    EXPECT_EQ(reader.source->read(1).status, Status::EndOfStream);
}

TEST_F(WavWriterTest, RejectsUnsupportedFormatBeforeCreatingDestination) {
    const AudioFormat format{48000, 2, SampleRepresentation::Signed16, std::nullopt};
    EXPECT_EQ(open_wav_encoder(path(), format).status, Status::UnsupportedFormat);
    EXPECT_FALSE(std::filesystem::exists(path()));
    EXPECT_EQ(open_wav_encoder({}, format).status, Status::InvalidArgument);
}

TEST_F(WavWriterTest, MismatchedBlockFailsAndCannotBeFinalized) {
    const AudioFormat format{48000, 2, SampleRepresentation::Float32, std::nullopt};
    auto writer = open_wav_encoder(path(), format);
    ASSERT_EQ(writer.status, Status::Ok);
    auto block = AudioBuffer::create(format, BufferLayout::Planar, 2, 2);
    ASSERT_EQ(block.status, Status::Ok);
    EXPECT_EQ(writer.encoder->write(block.buffer->view()), Status::InvalidArgument);
    EXPECT_EQ(writer.encoder->close(), Status::InvalidArgument);
    EXPECT_EQ(writer.encoder->write(block.buffer->view()), Status::InvalidArgument);
}

TEST_F(WavWriterTest, ReportsOpenFailure) {
    const AudioFormat format{48000, 1, SampleRepresentation::Float32, std::nullopt};
    EXPECT_EQ(open_wav_encoder(directory_ / "missing" / "out.wav", format).status,
        Status::IoError);
}

#ifdef __linux__
TEST_F(WavWriterTest, ReportsDeviceWriteOrFinalizationFailure) {
    const AudioFormat format{48000, 1, SampleRepresentation::Float32, std::nullopt};
    if (!std::filesystem::exists("/dev/full")) {
        GTEST_SKIP() << "/dev/full is unavailable";
    }
    auto writer = open_wav_encoder("/dev/full", format);
    if (writer.status == Status::Ok) {
        EXPECT_EQ(writer.encoder->close(), Status::IoError);
    } else {
        EXPECT_EQ(writer.status, Status::IoError);
    }
}
#endif

}
}
