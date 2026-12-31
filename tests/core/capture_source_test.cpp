#include "core/io/capture_source.hpp"

#include <condition_variable>
#include <future>
#include <mutex>
#include <thread>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

struct FakeState {
    std::mutex mutex;
    std::condition_variable changed;
    bool started = false;
    bool disconnect = false;
    bool stop = false;
    bool exited = false;
    unsigned stops = 0;
};

// Fake backend exercises the same source lifecycle used by the real device.
class FakeCaptureBackend final : public detail::CaptureBackend {
public:
    FakeCaptureBackend(std::shared_ptr<FakeState> state, bool emit, bool fail = false)
        : state_(std::move(state)), emit_(emit), fail_(fail) {}
    ~FakeCaptureBackend() override { stop(); }
    const AudioFormat& format() const noexcept override { return format_; }
    Status start(detail::CaptureQueue& queue) noexcept override {
        if (fail_) return Status::IoError;
        try {
            worker_ = std::thread([this, &queue] {
                if (emit_) {
                    const float frames[] = {0.25f, -0.25f, 0.5f, -0.5f};
                    queue.push(frames, 2);
                }
                std::unique_lock lock(state_->mutex);
                state_->started = true;
                state_->changed.notify_all();
                state_->changed.wait(lock, [&] { return state_->stop || state_->disconnect; });
                if (state_->disconnect && !state_->stop) {
                    lock.unlock();
                    queue.finish(Status::IoError);
                    lock.lock();
                }
                state_->exited = true;
                state_->changed.notify_all();
            });
            return Status::Ok;
        } catch (...) {
            return Status::ResourceExhausted;
        }
    }
    void stop() noexcept override {
        {
            std::lock_guard lock(state_->mutex);
            if (stopped_) return;
            stopped_ = true;
            ++state_->stops;
            state_->stop = true;
            state_->changed.notify_all();
        }
        if (worker_.joinable()) worker_.join();
    }
private:
    std::shared_ptr<FakeState> state_;
    bool emit_;
    bool fail_;
    bool stopped_ = false;
    std::thread worker_;
    AudioFormat format_{48000, 2, SampleRepresentation::Float32, std::nullopt};
};

TEST(CaptureSource, FakeBackendDeliversOwnedFramesAndCloseJoinsCallback) {
    auto state = std::make_shared<FakeState>();
    auto result = detail::make_capture_source(
        std::make_unique<FakeCaptureBackend>(state, true), 8);
    ASSERT_EQ(result.status, Status::Ok);
    ASSERT_TRUE(result.source);
    EXPECT_EQ(result.source->format().sample_rate_hz, 48000u);
    EXPECT_EQ(result.source->format().channel_count, 2u);
    EXPECT_FALSE(result.source->total_frames());
    auto block = result.source->read(8);
    ASSERT_EQ(block.status, Status::Ok);
    ASSERT_TRUE(block.buffer);
    ASSERT_EQ(block.buffer->frame_count(), 2u);
    EXPECT_FLOAT_EQ(block.buffer->view().channel_data<float>(0)[0], 0.25f);
    EXPECT_FLOAT_EQ(block.buffer->view().channel_data<float>(1)[0], -0.25f);
    EXPECT_EQ(result.source->close(), Status::Ok);
    EXPECT_EQ(result.source->close(), Status::Ok);
    EXPECT_EQ(result.source->read(1).status, Status::EndOfStream);
    EXPECT_FLOAT_EQ(block.buffer->view().channel_data<float>(0)[2], 0.5f);
    std::lock_guard lock(state->mutex);
    EXPECT_TRUE(state->exited);
    EXPECT_EQ(state->stops, 1u);
}

TEST(CaptureSource, CloseUnblocksReaderAndWaitsForBackend) {
    auto state = std::make_shared<FakeState>();
    auto result = detail::make_capture_source(
        std::make_unique<FakeCaptureBackend>(state, false), 8);
    ASSERT_EQ(result.status, Status::Ok);
    std::promise<void> started;
    auto reader = std::async(std::launch::async, [&] {
        started.set_value();
        return result.source->read(1).status;
    });
    started.get_future().wait();
    EXPECT_EQ(result.source->close(), Status::Ok);
    EXPECT_EQ(reader.get(), Status::EndOfStream);
    std::lock_guard lock(state->mutex);
    EXPECT_TRUE(state->exited);
    EXPECT_EQ(state->stops, 1u);
}

TEST(CaptureSource, FakeDisconnectAndStartFailureAreTerminal) {
    auto state = std::make_shared<FakeState>();
    auto result = detail::make_capture_source(
        std::make_unique<FakeCaptureBackend>(state, false), 8);
    ASSERT_EQ(result.status, Status::Ok);
    {
        std::unique_lock lock(state->mutex);
        state->changed.wait(lock, [&] { return state->started; });
        state->disconnect = true;
        state->changed.notify_all();
    }
    EXPECT_EQ(result.source->read(1).status, Status::IoError);
    EXPECT_EQ(result.source->close(), Status::Ok);
    EXPECT_EQ(result.source->read(1).status, Status::IoError);
    auto failed_state = std::make_shared<FakeState>();
    auto failed = detail::make_capture_source(
        std::make_unique<FakeCaptureBackend>(failed_state, false, true), 8);
    EXPECT_EQ(failed.status, Status::IoError);
    EXPECT_EQ(failed.source, nullptr);
    EXPECT_EQ(failed_state->stops, 1u);
    EXPECT_EQ(detail::make_capture_source(nullptr, 8).status, Status::InvalidArgument);
}

}
}
