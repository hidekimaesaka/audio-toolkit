#include "core/gain_processor.hpp"
#include "core/processing_pipeline.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#endif

namespace {
using namespace audio_toolkit;
using Clock = std::chrono::steady_clock;
constexpr unsigned iterations = 2000;
constexpr unsigned setup_iterations = 300;

double seconds(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}
void check(bool ok) {
    if (!ok) {
        std::cerr << "Benchmark operation failed\n";
        std::exit(1);
    }
}
std::string cpu_name() {
#ifdef __linux__
    std::ifstream file("/proc/cpuinfo");
    std::string line;
    while (std::getline(file, line)) {
        if (line.rfind("model name", 0) == 0) {
            const auto colon = line.find(':');
            return colon == std::string::npos ? line : line.substr(colon + 2);
        }
    }
#elif defined(_WIN32)
    if (const char* cpu = std::getenv("PROCESSOR_IDENTIFIER")) return cpu;
#endif
    return "not detected; record CPU separately";
}
std::size_t peak_rss_bytes() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    counters.cb = sizeof(counters);
    return GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))
        ? static_cast<std::size_t>(counters.PeakWorkingSetSize) : 0;
#elif defined(__APPLE__)
    rusage usage{};
    return getrusage(RUSAGE_SELF, &usage) == 0 ? static_cast<std::size_t>(usage.ru_maxrss) : 0;
#elif defined(__unix__)
    rusage usage{};
    return getrusage(RUSAGE_SELF, &usage) == 0 ? static_cast<std::size_t>(usage.ru_maxrss) * 1024 : 0;
#else
    return 0;
#endif
}
void gain_benchmark(std::uint32_t channels, std::size_t frames, bool inplace) {
    const AudioFormat format{48000, channels, SampleRepresentation::Float32, std::nullopt};
    auto input = AudioBuffer::create(format, BufferLayout::Interleaved, frames, frames);
    auto output = AudioBuffer::create(format, BufferLayout::Interleaved, frames, frames);
    check(input.buffer && output.buffer);
    auto view = input.buffer->mutable_view();
    for (std::size_t c = 0; c < channels; ++c)
        for (std::size_t f = 0; f < frames; ++f)
            view.channel_data<float>(c)[f * view.frame_stride()] = 0.25f;
    GainProcessor gain;
    check(gain.prepare(format, BufferLayout::Interleaved, frames, {{"linear_gain", 1.0}}) == Status::Ok);
    auto target = inplace ? input.buffer->mutable_view() : output.buffer->mutable_view();
    for (unsigned i = 0; i < 50; ++i)
        check(gain.process(input.buffer->view(), target).status == Status::Ok);
    const auto start = Clock::now();
    for (unsigned i = 0; i < iterations; ++i)
        check(gain.process(input.buffer->view(), target).status == Status::Ok);
    const double elapsed = seconds(start);
    const float checksum = target.channel_data<float>(channels - 1)[(frames - 1) * target.frame_stride()];
    std::cout << "gain channels=" << channels << " frames=" << frames
              << " mode=" << (inplace ? "in-place" : "separate")
              << " iterations=" << iterations << " frames/s=" << frames * iterations / elapsed
              << " us/block=" << elapsed * 1e6 / iterations
              << " checksum=" << checksum << '\n';
}

class MemorySource final : public AudioSource {
public:
    MemorySource(AudioFormat format, std::size_t count) : format_(std::move(format)), remaining_(count) {}
    const AudioFormat& format() const noexcept override { return format_; }
    AudioBufferResult read(std::size_t frames) noexcept override {
        if (!remaining_) return {Status::EndOfStream, std::nullopt};
        --remaining_;
        auto block = AudioBuffer::create(format_, BufferLayout::Interleaved, frames, frames);
        if (block.buffer) {
            auto out = block.buffer->mutable_view();
            out.channel_data<float>(0)[0] = 0.25f;
        }
        return block;
    }
    Status close() noexcept override { return Status::Ok; }
private:
    AudioFormat format_;
    std::size_t remaining_;
};
class MemorySink final : public AudioEncoder {
public:
    explicit MemorySink(double& checksum) : checksum_(checksum) {}
    Status write(AudioBufferView block) noexcept override {
        checksum_ += block.channel_data<float>(0)[0];
        return Status::Ok;
    }
    Status close() noexcept override { return Status::Ok; }
private:
    double& checksum_;
};
PipelineResult run_memory(std::uint32_t channels, std::size_t frames,
    std::size_t blocks, double& checksum) {
    AudioFormat format{48000, channels, SampleRepresentation::Float32, std::nullopt};
    std::vector<PipelineStage> stages;
    stages.push_back({std::make_unique<GainProcessor>(), {{"linear_gain", 0.5}}});
    return run_pipeline(std::make_unique<MemorySource>(format, blocks), std::move(stages),
        [&checksum]() -> AudioEncoderResult {
            return {Status::Ok, std::make_unique<MemorySink>(checksum)};
        }, frames);
}
void pipeline_benchmark(std::uint32_t channels, std::size_t frames) {
    double checksum = 0;
    for (int i = 0; i < 5; ++i) check(run_memory(channels, frames, 5, checksum).status == Status::Ok);
    auto start = Clock::now();
    for (unsigned i = 0; i < setup_iterations; ++i)
        check(run_memory(channels, frames, 0, checksum).status == Status::Ok);
    const double setup = seconds(start) / setup_iterations;
    start = Clock::now();
    const auto result = run_memory(channels, frames, iterations, checksum);
    const double total = seconds(start);
    check(result.status == Status::Ok && result.input_blocks == iterations);
    std::cout << "pipeline channels=" << channels << " frames=" << frames
              << " setup_iterations=" << setup_iterations << " blocks=" << iterations
              << " empty_setup_us=" << setup * 1e6
              << " total_us_per_block=" << total * 1e6 / iterations
              << " estimated_after_setup_us_per_block=" << std::max(0.0, total - setup) * 1e6 / iterations
              << " checksum=" << checksum << '\n';
}
void allocation_benchmark(std::uint32_t channels, std::size_t frames) {
    AudioFormat format{48000, channels, SampleRepresentation::Float32, std::nullopt};
    std::size_t checksum = 0;
    for (unsigned i = 0; i < 50; ++i) {
        auto block = AudioBuffer::create(format, BufferLayout::Interleaved, frames, frames);
        check(block.status == Status::Ok && block.buffer);
        checksum += block.buffer->capacity_frames();
    }
    auto start = Clock::now();
    for (unsigned i = 0; i < iterations; ++i) {
        auto block = AudioBuffer::create(format, BufferLayout::Interleaved, frames, frames);
        check(block.status == Status::Ok && block.buffer);
        checksum += block.buffer->capacity_frames();
    }
    const auto elapsed = seconds(start);
    std::cout << "allocation channels=" << channels << " frames=" << frames
              << " iterations=" << iterations << " us/allocation=" << elapsed * 1e6 / iterations
              << " payload_bytes=" << frames * channels * sizeof(float)
              << " checksum=" << checksum << '\n';
}
}

int main() {
#ifdef _WIN32
    const char* os = "Windows";
#elif defined(__APPLE__)
    const char* os = "macOS";
#elif defined(__linux__)
    const char* os = "Linux";
#else
    const char* os = "other";
#endif
    std::cout << std::fixed << std::setprecision(3)
              << "os=" << os << " cpu=" << cpu_name()
              << " build=" << AUDIO_TOOLKIT_BUILD_CONFIG << " compiler="
#if defined(__clang__)
              << "Clang " << __clang_version__
#elif defined(_MSC_VER)
              << "MSVC " << _MSC_VER
#elif defined(__GNUC__)
              << "GCC " << __VERSION__
#else
              << "unknown"
#endif
              << " format=Float32,interleaved,48000Hz\n";
    for (auto channels : {1u, 2u}) {
        for (auto frames : {256u, 1024u, 4096u}) {
            gain_benchmark(channels, frames, false);
            gain_benchmark(channels, frames, true);
            pipeline_benchmark(channels, frames);
            allocation_benchmark(channels, frames);
        }
    }
    std::cout << "process_peak_rss_bytes=" << peak_rss_bytes()
              << " (0 means unavailable; includes whole process)\n";
}
