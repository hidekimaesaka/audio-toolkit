#include "core/io/capture_source.hpp"

#include <limits>
#include <mutex>
#include <new>
#include <utility>

namespace audio_toolkit::detail {
namespace {

class CaptureSource final : public AudioSource {
public:
    CaptureSource(std::unique_ptr<CaptureBackend> backend, std::size_t frames)
        : backend_(std::move(backend)), queue_(backend_->format(), frames) {}
    ~CaptureSource() override { (void)close(); }
    Status start() noexcept { return backend_->start(queue_); }
    const AudioFormat& format() const noexcept override { return queue_.format(); }
    AudioBufferResult read(std::size_t frames) noexcept override { return queue_.read(frames); }
    Status close() noexcept override {
        std::lock_guard lock(close_mutex_);
        queue_.finish(Status::EndOfStream);
        if (!closed_) {
            // Never hold the queue lock while waiting for the backend.
            backend_->stop();
            closed_ = true;
        }
        return Status::Ok;
    }
private:
    std::unique_ptr<CaptureBackend> backend_;
    CaptureQueue queue_;
    std::mutex close_mutex_;
    bool closed_ = false;
};

}

AudioSourceResult make_capture_source(
    std::unique_ptr<CaptureBackend> backend, std::size_t queue_frames) noexcept {
    if (!backend || queue_frames == 0) return {Status::InvalidArgument, nullptr};
    const auto& format = backend->format();
    if (format.validate() != Status::Ok || format.representation != SampleRepresentation::Float32)
        return {Status::UnsupportedFormat, nullptr};
    if (queue_frames > std::numeric_limits<std::size_t>::max() / format.channel_count ||
        queue_frames * format.channel_count > std::numeric_limits<std::size_t>::max() / sizeof(float))
        return {Status::ResourceExhausted, nullptr};
    try {
        auto source = std::make_unique<CaptureSource>(std::move(backend), queue_frames);
        const auto status = source->start();
        if (status != Status::Ok) return {status, nullptr};
        return {Status::Ok, std::move(source)};
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, nullptr};
    } catch (...) {
        return {Status::InternalError, nullptr};
    }
}

}
