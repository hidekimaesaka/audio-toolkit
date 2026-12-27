# Read a decoded block through the I/O adapter

Use the private C++ I/O interface in `core/io/audio_io.hpp` and link against
`audio_toolkit_io`. `open_audio_decoder(path)` returns a status and, on
success, an owning `AudioSource` pointer. The source reports the decoded
sample rate and channel count before the first read. This adapter delivers
interleaved 32-bit float samples at the input rate and channel count, leaving
the speaker map absent.

Request up to a given number of frames with `source->read(1024)`. A successful
result contains an owned `AudioBuffer`; check its frame count because the
final block can be shorter than requested. `EndOfStream` means no block was
returned and there are no more frames. Call `close()` to release the input
explicitly, or let the owning pointer go out of scope. Buffers returned by
`read()` own their samples independently of the decoder.

Build the [demo](../../examples/io_adapter_demo.cpp) with the
[vcpkg toolchain](../dependency-management.md), then pass it a WAV file:

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/io_adapter_demo input.wav
ctest --test-dir build --output-on-failure
```

The demo prints the decoded format and frame count of the first block, or
an error category if the file cannot be opened. Try a mono WAV, a stereo
WAV, and a missing path. The adapter uses miniaudio's built-in file
decoders; the supported WAV encodings and malformed-file behavior will be
specified with the WAV reader. The same pull interface is available for a
future capture source, and `AudioEncoder` defines the corresponding output
seam.
