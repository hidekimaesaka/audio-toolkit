#include "core/effect_registry.hpp"

#include <iostream>

int main() {
    using namespace audio_toolkit;
    auto result = create_builtin_effect_registry();
    if (result.status != Status::Ok) {
        std::cerr << "Registry construction failed: " << to_string(result.status) << '\n';
        return 1;
    }
    for (const auto& effect : result.registry->list()) {
        std::cout << effect.capabilities.id << " — " << effect.capabilities.name
                  << " (schema " << effect.schema_version << ")\n";
    }
    const auto* gain = result.registry->find("gain");
    if (!gain) return 1;
    for (const auto& p : gain->capabilities.parameters) {
        std::cout << p.id << ": " << p.display_name << ", finite double, "
                  << p.minimum << ".." << p.maximum << ", default " << p.default_value
                  << " " << p.units << '\n';
    }
    auto created = result.registry->create("gain", {{"linear_gain", 0.5}});
    if (created.status != Status::Ok) return 1;
    const AudioFormat format{48000, 2, SampleRepresentation::Float32, std::nullopt};
    if (created.processor->prepare(format, BufferLayout::Interleaved, 1024,
            created.parameters) != Status::Ok) return 1;
    std::cout << "Gain created and prepared\n";
    auto unknown = result.registry->create("delay", {});
    std::cout << "delay: " << to_string(unknown.status) << '\n';
    return unknown.status == Status::UnknownEffect ? 0 : 1;
}
