#include "core/gain_processor.hpp"
#include "core/processing_pipeline.hpp"

#include <bit>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

void append(std::vector<unsigned char>& out, std::uint32_t value, unsigned width) {
    for (unsigned i = 0; i < width; ++i) out.push_back(static_cast<unsigned char>(value >> (8 * i)));
}

// Synthetic alternating ±0.5 signals, with opposite stereo channel polarity.
std::vector<unsigned char> fixture(unsigned encoding, unsigned bits,
    unsigned channels, unsigned frames) {
    const unsigned stride = channels * bits / 8;
    const unsigned size = stride * frames;
    std::vector<unsigned char> bytes{'R','I','F','F'};
    append(bytes, 36 + size + (size & 1u), 4);
    bytes.insert(bytes.end(), {'W','A','V','E','f','m','t',' '});
    append(bytes, 16, 4);
    append(bytes, encoding, 2);
    append(bytes, channels, 2);
    append(bytes, 48000, 4);
    append(bytes, 48000 * stride, 4);
    append(bytes, stride, 2);
    append(bytes, bits, 2);
    bytes.insert(bytes.end(), {'d','a','t','a'});
    append(bytes, size, 4);
    for (unsigned f = 0; f < frames; ++f) {
        for (unsigned c = 0; c < channels; ++c) {
            const bool positive = (f + c) % 2 == 0;
            std::uint32_t sample;
            if (encoding == 3) sample = std::bit_cast<std::uint32_t>(positive ? 0.5f : -0.5f);
            else if (bits == 8) sample = positive ? 192 : 64;
            else {
                const auto half = std::uint32_t{1} << (bits - 2);
                sample = positive ? half : 0u - half;
            }
            append(bytes, sample, bits / 8);
        }
    }
    if (size & 1u) bytes.push_back(0);
    return bytes;
}

class FullFlowTest : public testing::Test {
protected:
    void SetUp() override {
        dir = std::filesystem::temp_directory_path() /
            ("audio-toolkit-flow-" + std::to_string(std::random_device{}()));
        ASSERT_TRUE(std::filesystem::create_directory(dir));
    }
    void TearDown() override {
        std::error_code ec;
        if (!dir.empty()) std::filesystem::remove_all(dir, ec);
        EXPECT_FALSE(ec);
    }
    void write(const std::vector<unsigned char>& bytes) {
        std::ofstream file(dir / "in.wav", std::ios::binary);
        file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        file.close();
        ASSERT_TRUE(file);
    }
    std::filesystem::path dir;
};

std::vector<PipelineStage> gain_stage(double gain) {
    std::vector<PipelineStage> stages;
    stages.push_back({std::make_unique<GainProcessor>(), {{"linear_gain", gain}}});
    return stages;
}

struct SinkTrace {
    unsigned writes = 0;
    unsigned closes = 0;
    bool destroyed = false;
};

class FailingSink final : public AudioEncoder {
public:
    explicit FailingSink(std::shared_ptr<SinkTrace> trace) : trace_(std::move(trace)) {}
    ~FailingSink() override { trace_->destroyed = true; }
    Status write(AudioBufferView) noexcept override {
        return ++trace_->writes == 2 ? Status::IoError : Status::Ok;
    }
    Status close() noexcept override {
        ++trace_->closes;
        return Status::Ok;
    }
private:
    std::shared_ptr<SinkTrace> trace_;
};

TEST_F(FullFlowTest, EverySupportedEncodingAndBlockSizePreservesSamplesAndMetadata) {
    for (const auto [encoding, bits] : {
            std::pair{1u, 8u}, {1u, 16u}, {1u, 24u}, {1u, 32u}, {3u, 32u}}) {
        for (unsigned channels : {1u, 2u}) {
            for (unsigned frames : {0u, 5u}) {
                ASSERT_NO_FATAL_FAILURE(write(fixture(encoding, bits, channels, frames)));
                for (std::size_t block_size : {1u, 2u, 8u}) {
                    for (double gain : {0.0, 0.5, 1.0}) {
                        SCOPED_TRACE("format=" + std::to_string(encoding) + "/" +
                            std::to_string(bits) + " channels=" + std::to_string(channels) +
                            " frames=" + std::to_string(frames) + " block=" +
                            std::to_string(block_size) + " gain=" + std::to_string(gain));
                        auto input = open_wav_decoder(dir / "in.wav");
                        ASSERT_EQ(input.status, Status::Ok);
                        const auto format = input.source->format();
                        auto result = run_pipeline(std::move(input.source), gain_stage(gain),
                            [&, format] { return open_wav_encoder(dir / "out.wav", format); },
                            block_size);
                        ASSERT_EQ(result.status, Status::Ok);
                        EXPECT_EQ(result.input_blocks, (frames + block_size - 1) / block_size);
                        EXPECT_EQ(result.drain_blocks, 0u);
                        auto output = open_wav_decoder(dir / "out.wav");
                        ASSERT_EQ(output.status, Status::Ok);
                        EXPECT_EQ(output.source->format().sample_rate_hz, 48000u);
                        EXPECT_EQ(output.source->format().channel_count, channels);
                        EXPECT_EQ(output.source->format().representation, SampleRepresentation::Float32);
                        EXPECT_FALSE(output.source->format().channel_map);
                        EXPECT_EQ(output.source->total_frames(), frames);
                        if (frames) {
                            auto decoded = output.source->read(frames);
                            ASSERT_EQ(decoded.status, Status::Ok);
                            auto view = decoded.buffer->view();
                            ASSERT_EQ(view.frame_count(), frames);
                            for (unsigned f = 0; f < frames; ++f) {
                                for (unsigned c = 0; c < channels; ++c) {
                                    const float expected = ((f + c) % 2 == 0 ? 0.5f : -0.5f) * gain;
                                    EXPECT_NEAR(view.channel_data<float>(c)[f * view.frame_stride()],
                                        expected, 1e-6f);
                                }
                            }
                        }
                        EXPECT_EQ(output.source->read(1).status, Status::EndOfStream);
                        EXPECT_EQ(output.source->close(), Status::Ok);
                    }
                }
            }
        }
    }
}

TEST_F(FullFlowTest, RejectsBadInputsAndInvalidGainBeforeOpeningOutput) {
    ASSERT_NO_FATAL_FAILURE(write({'b', 'a', 'd'}));
    EXPECT_NE(open_wav_decoder(dir / "in.wav").status, Status::Ok);
    auto unsupported = fixture(1, 16, 1, 2);
    unsupported[20] = 6;
    ASSERT_NO_FATAL_FAILURE(write(unsupported));
    EXPECT_EQ(open_wav_decoder(dir / "in.wav").status, Status::UnsupportedFormat);
    ASSERT_NO_FATAL_FAILURE(write(fixture(1, 16, 1, 2)));
    auto input = open_wav_decoder(dir / "in.wav");
    ASSERT_EQ(input.status, Status::Ok);
    const auto format = input.source->format();
    bool factory_called = false;
    auto result = run_pipeline(std::move(input.source), gain_stage(17),
        [&] {
            factory_called = true;
            return open_wav_encoder(dir / "out.wav", format);
        }, 2);
    EXPECT_EQ(result.status, Status::InvalidArgument);
    EXPECT_FALSE(factory_called);
    EXPECT_FALSE(std::filesystem::exists(dir / "out.wav"));
}

TEST_F(FullFlowTest, ReportsOutputOpenFailureAndReleasesInput) {
    ASSERT_NO_FATAL_FAILURE(write(fixture(1, 16, 2, 5)));
    auto input = open_wav_decoder(dir / "in.wav");
    ASSERT_EQ(input.status, Status::Ok);
    const auto format = input.source->format();
    auto result = run_pipeline(std::move(input.source), gain_stage(0.5),
        [&] { return open_wav_encoder(dir / "missing" / "out.wav", format); }, 2);
    EXPECT_EQ(result.status, Status::IoError);
    EXPECT_EQ(result.input_blocks, 0u);
    EXPECT_FALSE(std::filesystem::exists(dir / "missing" / "out.wav"));
    EXPECT_TRUE(std::filesystem::remove(dir / "in.wav"));
}

TEST_F(FullFlowTest, WriteFailureDoesNotFinalizeOrForwardLaterBlocks) {
    ASSERT_NO_FATAL_FAILURE(write(fixture(1, 16, 2, 5)));
    auto input = open_wav_decoder(dir / "in.wav");
    ASSERT_EQ(input.status, Status::Ok);
    auto trace = std::make_shared<SinkTrace>();
    auto result = run_pipeline(std::move(input.source), gain_stage(0.5),
        [trace]() -> AudioEncoderResult {
            return {Status::Ok, std::make_unique<FailingSink>(trace)};
        }, 2);
    EXPECT_EQ(result.status, Status::IoError);
    EXPECT_EQ(result.input_blocks, 2u);
    EXPECT_EQ(trace->writes, 2u);
    EXPECT_EQ(trace->closes, 0u);
    EXPECT_TRUE(trace->destroyed);
    EXPECT_TRUE(std::filesystem::remove(dir / "in.wav"));
}

}
}
