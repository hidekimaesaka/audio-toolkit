#ifndef AUDIO_TOOLKIT_CORE_EFFECT_REGISTRY_HPP
#define AUDIO_TOOLKIT_CORE_EFFECT_REGISTRY_HPP

#include "core/audio_processor.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace audio_toolkit {

struct EffectDescriptor {
    std::uint32_t schema_version;
    std::string description;
    // Contains the identifier, display name and parameter schema. All
    // current parameters are finite doubles.
    ProcessorCapabilities capabilities;
};

struct EffectCreationResult {
    Status status;
    std::unique_ptr<AudioProcessor> processor;
    // Pass these values to prepare (or PipelineStage) without modification.
    std::vector<ParameterValue> parameters;
};

class EffectRegistry;
struct EffectRegistryResult {
    Status status;
    std::unique_ptr<EffectRegistry> registry;
    // On invalid registration, identifies the offending effect where possible.
    std::string diagnostic_id;
};

namespace detail {
using EffectFactory = std::unique_ptr<AudioProcessor> (*)();
struct EffectRegistration {
    EffectDescriptor descriptor;
    EffectFactory factory;
};
// Internal construction seam for trusted built-ins and validation tests.
// This creates a new registry; it never mutates an existing one.
[[nodiscard]] EffectRegistryResult build_registry(
    std::vector<EffectRegistration> registrations) noexcept;
}

// An engine-owned registry, fully constructed before publication.
// Borrowed descriptors remain valid until the registry is destroyed.
// Concurrent const reads/creation are safe while its lifetime is protected.
class EffectRegistry final {
public:
    EffectRegistry(const EffectRegistry&) = delete;
    EffectRegistry& operator=(const EffectRegistry&) = delete;

    [[nodiscard]] const std::vector<EffectDescriptor>& list() const noexcept { return descriptors_; }
    [[nodiscard]] const EffectDescriptor* find(std::string_view id) const noexcept;
    [[nodiscard]] EffectCreationResult create(std::string_view id,
        const std::vector<ParameterValue>& parameters) const noexcept;

private:
    EffectRegistry() = default;
    friend EffectRegistryResult detail::build_registry(
        std::vector<detail::EffectRegistration>) noexcept;
    std::vector<EffectDescriptor> descriptors_;
    std::vector<detail::EffectFactory> factories_;
};

[[nodiscard]] EffectRegistryResult create_builtin_effect_registry() noexcept;

}

#endif
