# Processing and memory benchmarks

These are exploratory measurements, not correctness tests, performance
gates, or hard real-time guarantees. Use a Release build and repeat runs on
an otherwise idle machine. With vcpkg available:

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DAUDIO_TOOLKIT_BUILD_BENCHMARKS=ON
cmake --build build-bench --config Release --parallel
./build-bench/benchmarks/audio_toolkit_benchmarks
```

Multi-config generators put the executable under
`build-bench/benchmarks/Release/`. On macOS record CPU using
`sysctl -n machdep.cpu.brand_string`; the executable may report it as
undetected. Record OS version, CPU, compiler and optimization flags with each
result. See [BASELINE.md](BASELINE.md) for one measured run.

The program uses interleaved Float32 at 48 kHz, mono and stereo, for blocks
of 256, 1024 and 4096 frames. A frame is one simultaneous sample per channel.
`frames/s` counts frames, not individual samples. `us/block` is average
wall-clock processing time, not audio duration or a latency guarantee.
Gain benchmarks call the real processor with gain 1 and compare exact
in-place and separate buffers. Both paths warm up, then process 2,000 blocks.
Checksums are consumed and printed so work remains observable.

The in-memory pipeline uses the actual `run_pipeline` and Gain processor,
excluding filesystem I/O. `empty_setup_us` averages 300 complete empty
operations including source/sink construction, preparation, drain and
teardown; it is not a pure prepare-only measurement. The 2,000-block run
includes buffer allocation and initialization by its synthetic source,
processing, and sink checksums. `estimated_after_setup_us_per_block` subtracts
the average empty-operation time once; noise can dominate such a subtraction.
This does not isolate dispatch overhead from Gain or allocations. Compare it
with the standalone Gain figures as a rough reference, not a controlled
apples-to-apples subtraction.

Allocation timing includes zero-initialization and destruction. Payload bytes
are `frames × channels × sizeof(float)` per buffer, excluding allocator and
object overhead. `process_peak_rss_bytes` is the OS-reported peak resident
memory for the **whole process** (`getrusage` on Unix/macOS,
`PeakWorkingSetSize` on Windows); it is not per-block allocation or a leak
measurement. Zero means unavailable. On Linux `ru_maxrss` is converted from
KiB; macOS reports bytes. The high-water mark can include runtime, libraries
and prior work and cannot be reset between cases.

Try another block size, channel count or gain in the source, then rebuild.
Compare multiple runs and inspect variance; frequency scaling, scheduling,
allocator behavior and compiler settings affect results.
