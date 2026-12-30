# Processor lifecycle

A processor accepts audio in blocks, not necessarily an entire recording at
once. Each input block carries a valid frame count; output storage has a
separate writable capacity. The caller must publish the returned frame count
on its output buffer before forwarding it.

The internal `AudioProcessor` interface validates capabilities, parameters,
format, layout, block size, output capacity and overlap before calling the
implementation. Supported states are created, prepared, processing,
draining, completed, failed and cancelled. A failed prepare or processing
callback leaves the processor failed. After a failed callback, its partial
output must not be forwarded. Validation failures before a processing
callback do not change the current state. `Status::InvalidArgument` represents
invalid state or invalid arguments in the current internal status model.

Parameters are finite doubles with inclusive bounds and defaults. Omitted
values are passed to `on_prepare` with their defaults. The initial interface
does not support parameter changes during processing, concurrent calls on
one instance or alignment requirements beyond the buffer's natural
alignment. The output format equals the prepared input format. A descriptor
must not advertise capabilities the implementation cannot provide.

After end-of-stream, call `drain` until it reports `complete`. Stateful
processors may return tail frames; forward each successful tail before the
next drain call. Reset is accepted only after completion and when advertised.
Cancellation is terminal. Calls borrow buffer views only for their duration;
callers serialize calls on each instance. This interface does not provide a
stable public C++ ABI or real-time guarantee.

Build and run the copy-processor example:

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/processor_lifecycle
ctest --test-dir build --output-on-failure
```

The example reports `invalid argument` for processing before preparation,
then processes four frames and completes drain. Try changing the prepared
maximum block size or passing a larger block: invalid capacities are rejected
before the processor accesses samples.
