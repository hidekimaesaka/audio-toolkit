#include "core/io/microphone.hpp"
#include "core/io/capture_queue.hpp"

#include <limits>
#include <atomic>
#include <mutex>
#include <new>
#include <utility>

#include <miniaudio.h>

namespace audio_toolkit {
namespace detail {

struct CaptureContext {
    ma_context context{};
    bool initialized = false;
    std::vector<CaptureDeviceInfo> devices;
    std::vector<ma_device_id> ids;
    ~CaptureContext() {
        if (initialized) ma_context_uninit(&context);
    }
};

class MicrophoneSource final : public AudioSource {
public:
    explicit MicrophoneSource(std::shared_ptr<CaptureContext> context)
        : context_(std::move(context)) {}
    ~MicrophoneSource() override { (void)close(); }

    Status open(const ma_device_id* id, std::size_t queue_frames) {
        ma_device_config config = ma_device_config_init(ma_device_type_capture);
        config.capture.pDeviceID = id;
        config.capture.format = ma_format_f32;
        config.dataCallback = &data_callback;
        config.notificationCallback = &notification_callback;
        config.pUserData = this;
        if (ma_device_init(&context_->context, &config, &device_) != MA_SUCCESS) {
            return Status::IoError;
        }
        initialized_ = true;
        format_ = {device_.sampleRate, device_.capture.channels,
            SampleRepresentation::Float32, std::nullopt};
        if (format_.validate() != Status::Ok || device_.capture.format != ma_format_f32 ||
            queue_frames > std::numeric_limits<std::size_t>::max() / format_.channel_count ||
            queue_frames * format_.channel_count >
                std::numeric_limits<std::size_t>::max() / sizeof(float)) {
            return Status::UnsupportedFormat;
        }
        queue_ = std::make_unique<CaptureQueue>(format_, queue_frames);
        callback_queue_.store(queue_.get(), std::memory_order_release);
        if (ma_device_start(&device_) != MA_SUCCESS) return Status::IoError;
        return Status::Ok;
    }

    const AudioFormat& format() const noexcept override { return format_; }
    AudioBufferResult read(std::size_t max_frames) noexcept override {
        return queue_->read(max_frames);
    }
    Status close() noexcept override {
        std::lock_guard lock(close_mutex_);
        if (queue_) queue_->finish(Status::EndOfStream);
        if (initialized_) {
            // Uninitialization stops and joins the backend before queue/context
            // destruction. Do not hold the queue mutex while joining callbacks.
            ma_device_uninit(&device_);
            initialized_ = false;
        }
        return Status::Ok;
    }

private:
    static void data_callback(ma_device* device, void*, const void* input,
        ma_uint32 frames) noexcept {
        auto* self = static_cast<MicrophoneSource*>(device->pUserData);
        if (auto* queue = self->callback_queue_.load(std::memory_order_acquire))
            queue->push(static_cast<const float*>(input), frames);
    }
    static void notification_callback(const ma_device_notification* notification) noexcept {
        if (notification->type == ma_device_notification_type_stopped ||
            notification->type == ma_device_notification_type_interruption_began ||
            notification->type == ma_device_notification_type_rerouted) {
            auto* self = static_cast<MicrophoneSource*>(notification->pDevice->pUserData);
            if (auto* queue = self->callback_queue_.load(std::memory_order_acquire))
                queue->finish(Status::IoError);
        }
    }
    std::shared_ptr<CaptureContext> context_;
    ma_device device_{};
    bool initialized_ = false;
    AudioFormat format_;
    std::unique_ptr<CaptureQueue> queue_;
    std::atomic<CaptureQueue*> callback_queue_{nullptr};
    std::mutex close_mutex_;
};

}

CaptureCatalogResult enumerate_capture_devices() noexcept {
    try {
        auto context = std::make_shared<detail::CaptureContext>();
        if (ma_context_init(nullptr, 0, nullptr, &context->context) != MA_SUCCESS)
            return {Status::IoError, nullptr};
        context->initialized = true;
        // The null backend synthesizes silence rather than capturing a device.
        if (context->context.backend == ma_backend_null)
            return {Status::IoError, nullptr};
        ma_device_info* infos = nullptr;
        ma_uint32 count = 0;
        if (ma_context_get_devices(&context->context, nullptr, nullptr, &infos, &count) != MA_SUCCESS)
            return {Status::IoError, nullptr};
        context->devices.reserve(count);
        context->ids.reserve(count);
        for (ma_uint32 i = 0; i < count; ++i) {
            context->devices.push_back({infos[i].name, infos[i].isDefault != 0});
            context->ids.push_back(infos[i].id);
        }
        return {Status::Ok, std::unique_ptr<CaptureCatalog>(new CaptureCatalog(std::move(context)))};
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, nullptr};
    } catch (...) {
        return {Status::InternalError, nullptr};
    }
}

const std::vector<CaptureDeviceInfo>& CaptureCatalog::devices() const noexcept {
    return context_->devices;
}

AudioSourceResult CaptureCatalog::open(std::optional<std::size_t> index,
    std::size_t queue_frames) const noexcept {
    if (queue_frames == 0 || (index && *index >= context_->ids.size()))
        return {Status::InvalidArgument, nullptr};
    if (context_->ids.empty()) return {Status::IoError, nullptr};
    try {
        auto source = std::make_unique<detail::MicrophoneSource>(context_);
        const auto status = source->open(index ? &context_->ids[*index] : nullptr, queue_frames);
        if (status != Status::Ok) return {status, nullptr};
        return {Status::Ok, std::move(source)};
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, nullptr};
    } catch (...) {
        return {Status::InternalError, nullptr};
    }
}

}
