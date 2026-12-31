#ifndef AUDIO_TOOLKIT_CORE_IO_MICROPHONE_HPP
#define AUDIO_TOOLKIT_CORE_IO_MICROPHONE_HPP

#include "core/io/audio_io.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace audio_toolkit {

struct CaptureDeviceInfo {
    std::string name;
    bool is_default;
};

namespace detail { struct CaptureContext; }
struct CaptureCatalogResult;

// An immutable enumeration snapshot. An index is meaningful only within the
// catalog that returned it; open devices keep the backend context alive.
class CaptureCatalog {
public:
    [[nodiscard]] const std::vector<CaptureDeviceInfo>& devices() const noexcept;
    // nullopt selects the system default. queue_frames bounds buffered audio.
    // read() blocks until at least one frame or a terminal error is available.
    [[nodiscard]] AudioSourceResult open(std::optional<std::size_t> index,
        std::size_t queue_frames) const noexcept;

private:
    explicit CaptureCatalog(std::shared_ptr<detail::CaptureContext> context)
        : context_(std::move(context)) {}
    friend CaptureCatalogResult enumerate_capture_devices() noexcept;
    std::shared_ptr<detail::CaptureContext> context_;
};

struct CaptureCatalogResult {
    Status status;
    std::unique_ptr<CaptureCatalog> catalog;
};

[[nodiscard]] CaptureCatalogResult enumerate_capture_devices() noexcept;

}

#endif
