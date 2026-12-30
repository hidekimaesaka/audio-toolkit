# Read WAV files in blocks

`open_wav_decoder(path)` validates a finite RIFF/WAVE file and opens it
through the miniaudio adapter. It returns an owning `AudioSource` with
format metadata and a known `total_frames()` before the first read.
The decoded buffers remain independent of the source lifetime.

## Supported inputs

The initial reader accepts little-endian RIFF/WAVE with unsigned 8-bit PCM,
signed 16/24/32-bit PCM, or 32-bit IEEE floating-point samples. It supports
one to eight channels at the source's positive sample rate. No resampling
or channel reordering occurs. Channel maps remain absent; count does not
imply speaker semantics. Extensible WAV, RF64, RIFX, compressed encodings,
multiple data chunks, and trailing bytes outside the declared RIFF extent
are not accepted by this initial implementation.

Output is interleaved `Float32`. Integer samples are normalized by their
power-of-two negative full-scale magnitude; unsigned 8-bit PCM is centered
at 128. Float input is not clamped, including values outside `[-1, 1]`.
Conversion from 24/32-bit integers can lose precision in Float32.

## Run the example

Build the [example](../../examples/read_wav.cpp) with the
[vcpkg toolchain](../dependency-management.md):

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/read_wav input.wav
ctest --test-dir build --output-on-failure
```

The program prints the format, declared total frames, and each block's
actual frame count while requesting 1024-frame blocks. For 2050 frames,
expect blocks of 1024, 1024, and 2 followed by `EndOfStream`. Empty WAVs
have a known total of zero, not unknown duration.

`InvalidArgument` reports malformed or truncated containers and contradictory
metadata. `UnsupportedFormat` reports unsupported encoding or scalar width.
`IoError` reports missing/inaccessible paths and read failures. An unexpected
end before the declared total is also an I/O failure, not successful completion.
The input must remain unchanged for the source lifetime. Try mono, stereo,
another sample rate, and a truncated copy; the last must fail rather than
silently report a shorter recording.

Tests generate original synthetic PCM/float inputs in temporary directories;
no recordings or third-party fixtures are required.
