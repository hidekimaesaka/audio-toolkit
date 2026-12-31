# Capture microphone audio

A frame contains one simultaneous sample per channel. Capture is an
unbounded stream: unlike a WAV file, its total frame count is unknown.
The adapter reports the actual callback sample rate and channel count and
produces owned interleaved Float32 blocks. It does not infer speaker maps.

With vcpkg configured:

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/capture_audio
ctest --test-dir build --output-on-failure
```

The example lists capture devices, opens the default and counts two seconds
of frames. With no device or no backend it prints an unavailable message.
To choose an enumerated device and a maximum block size, try
`./build/examples/capture_audio 0 512`. Device indexes are valid only for the
enumeration snapshot; use a new catalog after hardware changes. Permission
denial and unplugging can cause an I/O error. Backend disconnect notifications
are not guaranteed on every platform.

`read` blocks for at least one frame, and returns at most the requested number.
The callback copies samples into a preallocated bounded queue; returned buffers
own their samples. Queue overflow is terminal (`ResourceExhausted`) and queued
data is discarded, so dropped samples are never silently presented as a
continuous stream. A stopped, interrupted, rerouted or failed device is
terminal (`IoError`). `close` wakes blocked readers, stops the backend and
waits for callbacks before destroying device state; join readers before
destroying the source. No hard real-time guarantee is made: queue access uses
a mutex. Close may discard queued samples.
