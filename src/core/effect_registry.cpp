#include "core/effect_registry.hpp"
#include "core/gain_processor.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <utility>

namespace audio_toolkit {
namespace {

bool valid_id(std::string_view id) noexcept {
    if (id.empty() || id.front() < 'a' || id.front() > 'z') {
        return false;
    }
    return std::all_of(id.begin() + 1, id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

bool valid_descriptor(const EffectDescriptor& descriptor) noexcept {
    const auto& cap = descriptor.capabilities;
    if (descriptor.schema_version == 0 || !valid_id(cap.id) || cap.name.empty() ||
        cap.representations.empty() || cap.layouts.empty() || cap.min_channels == 0 ||
        cap.min_channels > cap.max_channels || cap.min_sample_rate == 0 ||
        cap.min_sample_rate > cap.max_sample_rate || cap.min_block_frames == 0 ||
        cap.min_block_frames > cap.max_block_frames || cap.required_alignment != 1 ||
        cap.concurrent_calls ||
        (cap.frame_behavior != FrameBehavior::SameAsInput &&
            cap.frame_behavior != FrameBehavior::Variable) ||
        (cap.aliasing != Aliasing::None && cap.aliasing != Aliasing::Exact)) {
        return false;
    }
    for (auto rep : cap.representations) {
        if (rep != SampleRepresentation::Float32 && rep != SampleRepresentation::Signed16 &&
            rep != SampleRepresentation::Signed32) return false;
    }
    for (auto layout : cap.layouts) {
        if (layout != BufferLayout::Interleaved && layout != BufferLayout::Planar) return false;
    }
    for (std::size_t i = 0; i < cap.parameters.size(); ++i) {
        const auto& p = cap.parameters[i];
        if (!valid_id(p.id) || p.display_name.empty() || !std::isfinite(p.minimum) ||
            !std::isfinite(p.maximum) || !std::isfinite(p.default_value) ||
            p.minimum > p.maximum || p.default_value < p.minimum ||
            p.default_value > p.maximum || p.mutable_between_blocks ||
            std::any_of(cap.parameters.begin(), cap.parameters.begin() + i,
                [&](const auto& prior) { return prior.id == p.id; })) return false;
    }
    return true;
}

std::unique_ptr<AudioProcessor> make_gain() {
    return std::make_unique<GainProcessor>();
}

}

namespace detail {
EffectRegistryResult build_registry(std::vector<EffectRegistration> registrations) noexcept {
    try {
        for (const auto& registration : registrations) {
            if (!registration.factory || !valid_descriptor(registration.descriptor)) {
                return {Status::InvalidArgument, nullptr, registration.descriptor.capabilities.id};
            }
        }
        std::sort(registrations.begin(), registrations.end(), [](const auto& a, const auto& b) {
            return a.descriptor.capabilities.id < b.descriptor.capabilities.id;
        });
        for (std::size_t i = 1; i < registrations.size(); ++i) {
            if (registrations[i - 1].descriptor.capabilities.id ==
                registrations[i].descriptor.capabilities.id) {
                return {Status::InvalidArgument, nullptr, registrations[i].descriptor.capabilities.id};
            }
        }
        auto registry = std::unique_ptr<EffectRegistry>(new EffectRegistry);
        registry->descriptors_.reserve(registrations.size());
        registry->factories_.reserve(registrations.size());
        for (auto& registration : registrations) {
            registry->descriptors_.push_back(std::move(registration.descriptor));
            registry->factories_.push_back(registration.factory);
        }
        return {Status::Ok, std::move(registry), {}};
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, nullptr, {}};
    } catch (...) {
        return {Status::InternalError, nullptr, {}};
    }
}
}

EffectRegistryResult create_builtin_effect_registry() noexcept {
    try {
        std::vector<detail::EffectRegistration> registrations;
        registrations.push_back({{1, "Scale audio samples by a linear gain.",
            gain_capabilities()}, &make_gain});
        return detail::build_registry(std::move(registrations));
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, nullptr, {}};
    } catch (...) {
        return {Status::InternalError, nullptr, {}};
    }
}

const EffectDescriptor* EffectRegistry::find(std::string_view id) const noexcept {
    const auto it = std::lower_bound(descriptors_.begin(), descriptors_.end(), id,
        [](const EffectDescriptor& d, std::string_view key) { return d.capabilities.id < key; });
    return it != descriptors_.end() && it->capabilities.id == id ? &*it : nullptr;
}

EffectCreationResult EffectRegistry::create(std::string_view id,
    const std::vector<ParameterValue>& parameters) const noexcept {
    if (!valid_id(id)) return {Status::InvalidArgument, nullptr, {}};
    const auto* descriptor = find(id);
    if (!descriptor) return {Status::UnknownEffect, nullptr, {}};
    if (validate_parameters(descriptor->capabilities.parameters, parameters) != Status::Ok) {
        return {Status::InvalidArgument, nullptr, {}};
    }
    try {
        auto values = parameters;
        const auto index = static_cast<std::size_t>(descriptor - descriptors_.data());
        auto processor = factories_[index]();
        if (!processor) return {Status::InternalError, nullptr, {}};
        return {Status::Ok, std::move(processor), std::move(values)};
    } catch (const std::bad_alloc&) {
        return {Status::ResourceExhausted, nullptr, {}};
    } catch (...) {
        return {Status::InternalError, nullptr, {}};
    }
}

}
