#include "core/io/capture_queue.hpp"

#include <future>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

const AudioFormat stereo{48000, 2, SampleRepresentation::Float32, std::nullopt};

TEST(CaptureQueue, CopiesBorrowedCallbackFramesAndWrapsWithoutChangingFormat) {
    detail::CaptureQueue queue(stereo, 3);
    float input[] = {1, 2, 3, 4};
    queue.push(input, 2);
    input[0] = 99;
    auto first = queue.read(1);
    ASSERT_EQ(first.status, Status::Ok);
    ASSERT_TRUE(first.buffer);
    EXPECT_EQ(first.buffer->view().format().sample_rate_hz, 48000u);
    EXPECT_EQ(first.buffer->view().format().channel_count, 2u);
    EXPECT_FLOAT_EQ(first.buffer->view().channel_data<float>(0)[0], 1);
    EXPECT_FLOAT_EQ(first.buffer->view().channel_data<float>(1)[0], 2);
    float next[] = {5, 6, 7, 8};
    queue.push(next, 2);
    auto wrapped = queue.read(3);
    ASSERT_EQ(wrapped.status, Status::Ok);
    const float* data = wrapped.buffer->view().channel_data<float>(0);
    for (std::size_t i = 0; i < 6; ++i) EXPECT_FLOAT_EQ(data[i], float(i + 3));
    EXPECT_FLOAT_EQ(first.buffer->view().channel_data<float>(0)[0], 1);
}

TEST(CaptureQueue, OverflowAndCaptureFailureAreTerminalWithoutPartialData) {
    detail::CaptureQueue queue(stereo, 2);
    float data[] = {1, 2, 3, 4, 5, 6};
    queue.push(data, 1);
    queue.push(data, 2);
    EXPECT_EQ(queue.read(1).status, Status::ResourceExhausted);
    queue.finish(Status::EndOfStream);
    EXPECT_EQ(queue.read(1).status, Status::ResourceExhausted);
    detail::CaptureQueue failed(stereo, 2);
    failed.push(nullptr, 1);
    EXPECT_EQ(failed.read(1).status, Status::IoError);
    EXPECT_EQ(failed.read(0).status, Status::InvalidArgument);
}

TEST(CaptureQueue, BlockingReaderWakesOnShutdownAndCallbackRaceIsSafe) {
    detail::CaptureQueue queue(stereo, 4096);
    std::promise<void> started;
    auto reader = std::async(std::launch::async, [&] {
        started.set_value();
        return queue.read(1).status;
    });
    started.get_future().wait();
    queue.finish(Status::EndOfStream);
    EXPECT_EQ(reader.get(), Status::EndOfStream);
    float sample[] = {1, 2};
    std::thread callback([&] {
        for (int i = 0; i < 1000; ++i) queue.push(sample, 1);
    });
    queue.finish(Status::EndOfStream);
    callback.join();
    EXPECT_EQ(queue.read(1).status, Status::EndOfStream);
}

}
}
