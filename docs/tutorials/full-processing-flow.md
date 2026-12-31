# WAV → Gain → WAV

The full flow decodes WAV to owned Float32 frames, processes blocks through
Gain and writes an IEEE Float32 WAV. Each frame has one sample per channel;
linear gain multiplies each sample, so 0.5 halves amplitude, not decibels.
The output preserves sample rate, channel order and frame count. It does not
preserve the original encoded bit depth: supported PCM and float inputs are
decoded to Float32. No clipping is applied.

Regenerate the original, synthetic fixture and run:

```sh
python3 tests/fixtures/generate_reference.py
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/full_processing_flow tests/fixtures/reference_stereo.wav 0.5 /tmp/gained.wav
./build/examples/read_wav /tmp/gained.wav
ctest --test-dir build --output-on-failure
```

The example prints 5 frames, 48000 Hz and 2 channels. The resulting left and
right samples are half the input within Float32 rounding. Try gain 0, 1, and
2; values outside 0–16 and non-finite values are rejected. Change the pipeline
block size in the example to experiment with a shorter last block. Use
different input and output paths: the output is overwritten. On processing
failure discard any partial output.

The tests generate deterministic mono and stereo PCM 8/16/24/32-bit and IEEE
Float32 inputs, and compare output to expected samples with absolute tolerance
`1e-6`. They cover empty input, short final blocks, errors and cleanup.
