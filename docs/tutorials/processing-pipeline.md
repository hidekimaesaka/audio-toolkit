# Linear processing pipeline

The pipeline pulls decoded frames from a source, passes each block through
ordered processor instances and writes successful output to a sink. It
prepares every processor and allocates separate scratch buffers before it
invokes the sink factory or reads input. Thus an incompatible chain does not
consume input or open the destination.

On end-of-stream, stages drain in order. Each tail block is processed by all
downstream stages before those stages drain. Empty streams are valid.
Cancellation is observed between calls using an optional atomic flag;
callbacks are not interrupted. On error or cancellation the sink is destroyed
without successful finalization. Any destination it created may contain
partial data and must be discarded.

The initial implementation is serial and uses interleaved buffers with one
unchanged format throughout the chain. Processors must accept one-frame
blocks, since the final input block or a tail may be that short. Separate
buffers are used even when a processor supports in-place processing. There is
no implicit conversion, block aggregation or real-time guarantee.

Build and run the example with two **different** paths:

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/pipeline_demo input.wav output.wav
./build/examples/read_wav output.wav
ctest --test-dir build --output-on-failure
```

The example runs a copying processor and prints input and drain block counts.
The WAV sink writes interleaved Float32; encoded integer input is decoded to
Float32 first. Output has the same sample rate, channels and frame count as
input. Try an input longer than 1,024 frames and change the block capacity
and copy-chain length in the example. Observe a shorter final block and zero
tail blocks for the stateless processor.

The pipeline owns its source and processors. Supply a sink factory that
returns a new sink, not an already opened destination. The caller must ensure
input and output do not refer to the same file and should use a fresh output
path: opening the WAV sink overwrites its destination.
