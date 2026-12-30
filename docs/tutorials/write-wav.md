# Write WAV files in blocks

The WAV sink serializes decoded samples into a RIFF/WAVE container. A
frame contains one simultaneous sample per channel. This initial sink
supports interleaved IEEE Float32, one to eight channels and no channel map.
It writes the exact floating-point values without clipping or conversion.
Other representations, planar blocks, and explicit channel maps are rejected.

The output path is overwritten when opened. Always call `close()` and check
its result: it writes the final RIFF and data sizes, flushes and closes the
file. After any failed operation, or if the writer is destroyed without a
successful close, the destination is incomplete and must be discarded; it
may remain on disk. No atomic replacement is promised. The sink rejects
data exceeding the 32-bit RIFF size limit.

Build and run the example using the
[vcpkg toolchain](../dependency-management.md):

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/write_wav output.wav
./build/examples/read_wav output.wav
ctest --test-dir build --output-on-failure
```

The example writes one second of a 440 Hz, quarter-amplitude signal at
48 kHz in 1,024-frame blocks; the reader reports 48,000 mono frames.
Try changing frequency, duration or block size and inspect the resulting
frame count. The sink rejects unsupported representations rather than
silently converting them.
