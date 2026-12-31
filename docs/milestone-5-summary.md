# Milestone 5: first audio processing slice

The first slice reads supported WAV input into Float32 blocks, applies a
linear Gain processor through the serial pipeline and writes Float32 WAV.
Microphone capture is a separate input path and does not block file processing.
The C++ interfaces are internal; this milestone does not ship bindings, a
stable C ABI, a CLI, or a GUI.

## Delivery map

| Work | Tutorial and example | Verification |
| --- | --- | --- |
| Metadata (#25) | [Audio metadata](tutorials/audio-metadata.md), `metadata_formats` | `AudioFormat` tests |
| Owned buffers (#26) | [Audio buffers](tutorials/audio-buffers.md), `audio_buffer_demo` | `AudioBuffer` tests |
| I/O adapter (#29) | [Miniaudio adapter](tutorials/miniaudio-adapter.md), `io_adapter_demo` | `IoAdapterTest` |
| WAV input (#30) | [Read WAV](tutorials/read-wav.md), `read_wav` | `WavReaderTest` |
| WAV output (#31) | [Write WAV](tutorials/write-wav.md), `write_wav` | `WavWriterTest` |
| Microphone (#32) | [Microphone capture](tutorials/microphone-capture.md), `capture_audio` | `CaptureQueue`, fake `CaptureSource` tests; optional hardware smoke test |
| Processor lifecycle (#33) | [Processor lifecycle](tutorials/processor-lifecycle.md), `processor_lifecycle` | `AudioProcessor` tests |
| Pipeline (#34) | [Processing pipeline](tutorials/processing-pipeline.md), `pipeline_demo` | `ProcessingPipeline` tests |
| Gain (#35) | [Apply gain](tutorials/apply-gain.md), `apply_gain` | `GainProcessor` tests |
| Effect discovery (#36) | [Effect discovery](tutorials/effect-discovery.md), `effect_discovery` | `EffectRegistry` tests |
| End-to-end verification (#37) | [Full processing flow](tutorials/full-processing-flow.md), `full_processing_flow` | `FullFlowTest`, synthetic fixtures |
| Benchmarks (#38) | [Benchmark instructions](../benchmarks/README.md) | [Recorded baseline](../benchmarks/BASELINE.md); no performance gate |

Tutorials contain build/run commands, expected output and experiments. The
tests cover supported WAV input encodings, mono and stereo, empty input,
different block sizes, metadata, numerical results and failure paths.
The output is IEEE Float32 regardless of the input WAV's encoded bit depth.
See the full-flow tutorial for numerical tolerance and fixture regeneration.

## Dependency notes

Metadata and owned buffers underpin both I/O and processing. The miniaudio
adapter precedes WAV input/output and microphone capture. Processor lifecycle
precedes the linear pipeline and Gain. Gain and WAV I/O enable the complete
file-processing test; effect discovery registers Gain but is not required by
the direct C++ example. Benchmarks follow the working core flow. Microphone
capture is independent of the WAV → Gain → WAV demonstration.

## Reproduce

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/full_processing_flow tests/fixtures/reference_stereo.wav 0.5 /tmp/gained.wav
ctest --test-dir build --output-on-failure
```

The example reports 5 stereo frames at 48 kHz and writes half-amplitude
Float32 WAV samples. Use a different input and output path. Hardware capture
is optional for tests; its backend and permissions vary by host. The recorded
benchmark is a single-machine observation, not a real-time guarantee.
