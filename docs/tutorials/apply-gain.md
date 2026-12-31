# Apply linear gain

Gain scales each sample's amplitude: `output = input × linear_gain`. It is
not a decibel value. For a decibel change `dB`, convert with
`linear_gain = 10^(dB / 20)`; for example, -6 dB is approximately 0.5012.

`GainProcessor` accepts finite gains from 0 to 16 inclusive, defaulting to 1.
The value is fixed during preparation. It accepts Float32, interleaved or
planar, with exact in-place or separate buffers. It preserves the format,
channel order and frame count. Signed integer buffers are rejected, so integer
rounding and saturation do not apply. The WAV reader decodes supported PCM
inputs to Float32; the output is IEEE Float32 WAV.

No clipping is applied: values beyond the usual [-1, 1] audio range remain
outside it. Float32 overflow produces signed infinity; NaN propagates, and
infinity multiplied by zero produces NaN. Finite results are rounded to
Float32. Downstream devices or tools may clip or reject such values.

With vcpkg installed and `VCPKG_ROOT` set, run:

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/apply_gain input.wav 0.5 output.wav
./build/examples/read_wav output.wav
ctest --test-dir build --output-on-failure
```

Use different input and output files; the output is overwritten. The resulting
WAV retains sample rate, channels and frame count, and its decoded amplitudes
are half the input within Float32 rounding. Try 0 (silence for finite input),
1 (unity), 2 (amplification), and 0.5012 (approximately -6 dB). If processing
fails, discard any partial output.
