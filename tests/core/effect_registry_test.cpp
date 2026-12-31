#include "core/effect_registry.hpp"
#include "core/gain_processor.hpp"

#include <atomic>
#include <limits>
#include <thread>

#include <gtest/gtest.h>

namespace audio_toolkit {
namespace {

std::atomic<int> calls{0};
std::unique_ptr<AudioProcessor> counted_factory() {
    ++calls;
    return std::make_unique<GainProcessor>();
}
std::unique_ptr<AudioProcessor> failing_factory() {
    throw std::bad_alloc();
}
detail::EffectRegistration registration(const char* id) {
    auto cap = gain_capabilities();
    cap.id = id;
    return {{1, "test", std::move(cap)}, &counted_factory};
}

TEST(EffectRegistry, DescriptorsMatchGainAndCreationUsesValidatedValues) {
    auto built = create_builtin_effect_registry();
    ASSERT_EQ(built.status, Status::Ok);
    ASSERT_NE(built.registry, nullptr);
    ASSERT_EQ(built.registry->list().size(), 1u);
    const auto* descriptor = built.registry->find("gain");
    ASSERT_NE(descriptor, nullptr);
    GainProcessor gain;
    const auto& actual = gain.capabilities();
    const auto& cap = descriptor->capabilities;
    EXPECT_EQ(descriptor->schema_version, 1u);
    EXPECT_EQ(cap.id, actual.id);
    EXPECT_EQ(cap.name, actual.name);
    EXPECT_EQ(cap.representations, actual.representations);
    EXPECT_EQ(cap.layouts, actual.layouts);
    EXPECT_EQ(cap.min_channels, actual.min_channels);
    EXPECT_EQ(cap.max_channels, actual.max_channels);
    EXPECT_EQ(cap.min_sample_rate, actual.min_sample_rate);
    EXPECT_EQ(cap.max_sample_rate, actual.max_sample_rate);
    EXPECT_EQ(cap.min_block_frames, actual.min_block_frames);
    EXPECT_EQ(cap.max_block_frames, actual.max_block_frames);
    EXPECT_EQ(cap.frame_behavior, actual.frame_behavior);
    EXPECT_EQ(cap.aliasing, actual.aliasing);
    EXPECT_EQ(cap.required_alignment, actual.required_alignment);
    EXPECT_EQ(cap.uses_internal_buffering, actual.uses_internal_buffering);
    EXPECT_EQ(cap.stateful, actual.stateful);
    EXPECT_EQ(cap.has_tail, actual.has_tail);
    EXPECT_EQ(cap.supports_reset, actual.supports_reset);
    EXPECT_EQ(cap.concurrent_instances, actual.concurrent_instances);
    EXPECT_EQ(cap.concurrent_calls, actual.concurrent_calls);
    ASSERT_EQ(cap.parameters.size(), 1u);
    EXPECT_EQ(cap.parameters[0].id, actual.parameters[0].id);
    EXPECT_EQ(cap.parameters[0].display_name, actual.parameters[0].display_name);
    EXPECT_EQ(cap.parameters[0].units, actual.parameters[0].units);
    EXPECT_DOUBLE_EQ(cap.parameters[0].minimum, actual.parameters[0].minimum);
    EXPECT_DOUBLE_EQ(cap.parameters[0].maximum, actual.parameters[0].maximum);
    EXPECT_DOUBLE_EQ(cap.parameters[0].default_value, actual.parameters[0].default_value);
    EXPECT_EQ(cap.parameters[0].mutable_between_blocks, actual.parameters[0].mutable_between_blocks);

    auto made = built.registry->create("gain", {{"linear_gain", 0.5}});
    ASSERT_EQ(made.status, Status::Ok);
    ASSERT_NE(made.processor, nullptr);
    EXPECT_EQ(made.processor->state(), ProcessorState::Created);
    const AudioFormat format{48000, 1, SampleRepresentation::Float32, std::nullopt};
    ASSERT_EQ(made.processor->prepare(format, BufferLayout::Interleaved, 1, made.parameters),
        Status::Ok);
    auto buffer = AudioBuffer::create(format, BufferLayout::Interleaved, 1, 1);
    ASSERT_TRUE(buffer.buffer);
    auto data = buffer.buffer->mutable_view().channel_data<float>(0);
    data[0] = 0.8f;
    ASSERT_EQ(made.processor->process(buffer.buffer->view(),
        buffer.buffer->mutable_view()).status, Status::Ok);
    EXPECT_FLOAT_EQ(data[0], 0.4f);
}

TEST(EffectRegistry, RejectsInvalidCreationBeforeInvokingFactory) {
    calls = 0;
    auto built = detail::build_registry({registration("gain")});
    ASSERT_TRUE(built.registry);
    EXPECT_EQ(built.registry->create("Gain", {}).status, Status::InvalidArgument);
    EXPECT_EQ(built.registry->create("../gain", {}).status, Status::InvalidArgument);
    EXPECT_EQ(built.registry->create("missing", {}).status, Status::UnknownEffect);
    EXPECT_EQ(built.registry->find("Gain"), nullptr);
    for (const auto& values : std::vector<std::vector<ParameterValue>>{
             {{"linear_gain", -1}}, {{"linear_gain", 17}},
             {{"linear_gain", std::numeric_limits<double>::quiet_NaN()}},
             {{"linear_gain", std::numeric_limits<double>::infinity()}},
             {{"wrong", 1}}, {{"linear_gain", 1}, {"linear_gain", 2}}}) {
        auto result = built.registry->create("gain", values);
        EXPECT_EQ(result.status, Status::InvalidArgument);
        EXPECT_EQ(result.processor, nullptr);
        EXPECT_TRUE(result.parameters.empty());
    }
    EXPECT_EQ(calls.load(), 0);
    EXPECT_EQ(built.registry->create("gain", {}).status, Status::Ok);
    EXPECT_EQ(calls.load(), 1);
}

TEST(EffectRegistry, ConstructionRejectsConflictsAndMalformedDescriptorsAtomically) {
    auto duplicate = detail::build_registry({registration("gain"), registration("gain")});
    EXPECT_EQ(duplicate.status, Status::InvalidArgument);
    EXPECT_EQ(duplicate.registry, nullptr);
    EXPECT_EQ(duplicate.diagnostic_id, "gain");
    auto invalid = registration("Gain");
    auto bad_id = detail::build_registry({registration("gain"), invalid});
    EXPECT_EQ(bad_id.status, Status::InvalidArgument);
    EXPECT_EQ(bad_id.registry, nullptr);
    auto dup_parameter = registration("gain");
    dup_parameter.descriptor.capabilities.parameters.push_back(
        dup_parameter.descriptor.capabilities.parameters[0]);
    EXPECT_EQ(detail::build_registry({dup_parameter}).status, Status::InvalidArgument);
    auto no_factory = registration("gain");
    no_factory.factory = nullptr;
    EXPECT_EQ(detail::build_registry({no_factory}).status, Status::InvalidArgument);
    auto bad_parameter = registration("gain");
    bad_parameter.descriptor.capabilities.parameters[0].id = "invalid/id";
    EXPECT_EQ(detail::build_registry({bad_parameter}).status, Status::InvalidArgument);
}

TEST(EffectRegistry, FactoryAllocationFailureDoesNotPublishProcessor) {
    auto entry = registration("gain");
    entry.factory = &failing_factory;
    auto built = detail::build_registry({entry});
    ASSERT_TRUE(built.registry);
    auto result = built.registry->create("gain", {{"linear_gain", 1}});
    EXPECT_EQ(result.status, Status::ResourceExhausted);
    EXPECT_EQ(result.processor, nullptr);
    EXPECT_TRUE(result.parameters.empty());
}

TEST(EffectRegistry, SortedConcurrentDiscoveryDoesNotCallFactories) {
    calls = 0;
    auto built = detail::build_registry({registration("zebra"), registration("alpha"),
        registration("gain")});
    ASSERT_TRUE(built.registry);
    ASSERT_EQ(built.registry->list().size(), 3u);
    EXPECT_EQ(built.registry->list()[0].capabilities.id, "alpha");
    EXPECT_EQ(built.registry->list()[1].capabilities.id, "gain");
    EXPECT_EQ(built.registry->list()[2].capabilities.id, "zebra");
    std::atomic<bool> valid{true};
    std::vector<std::thread> threads;
    for (int i = 0; i < 8; ++i) {
        threads.emplace_back([&] {
            for (int j = 0; j < 1000; ++j) {
                const auto* found = built.registry->find("gain");
                if (!found || found->capabilities.id != "gain" ||
                    built.registry->list().size() != 3) valid = false;
            }
        });
    }
    for (auto& thread : threads) thread.join();
    EXPECT_TRUE(valid.load());
    EXPECT_EQ(calls.load(), 0);
}

}
}
