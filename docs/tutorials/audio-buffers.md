# Own, write, and slice audio buffers

`AudioBuffer` owns decoded sample storage and its format. Allocate a stereo
float buffer with three readable frames and capacity for three frames:

```cpp
#include "core/audio_buffer.hpp"

using namespace audio_toolkit;

void write_stereo_frame() {
    const AudioFormat stereo{48000, 2, SampleRepresentation::Float32, std::nullopt};
    auto result = AudioBuffer::create(stereo, BufferLayout::Interleaved, 3, 3);
    if (!result.buffer) {
        // Use result.status to distinguish invalid dimensions, an
        // unsupported representation, and allocation failure.
        return;
    }

    const auto view = result.buffer->mutable_view();
    view.channel_data<float>(0)[view.frame_stride()] = 0.5f;
    view.channel_data<float>(1)[view.frame_stride()] = -0.5f;
}
```

Those writes target frame 1 (the second frame). In interleaved stereo the
stride is 2 scalar elements, so its left and right samples are at offsets
2 and 3 from the start of storage. In planar stereo the stride is 1, and
each channel has its own starting address. The two planes are separated by
the allocated frame capacity, even when fewer frames are readable.

Use `view()` for read-only access and `mutable_view()` to fill the backing
storage. Use the scalar type matching the representation: `float`,
`std::int16_t`, or `std::int32_t`. `channel_data` returns a null pointer for a
type mismatch, an out-of-range channel, or an empty accessible range. Read
only through the reported frame count and write only within the reported
capacity, using the scalar stride rather than assuming contiguous samples.
When filling spare capacity, use `set_frame_count()` to publish the readable
prefix after writing, then obtain a fresh view.

`view.slice(1, 2)` keeps frames 1 and 2 of a three-frame view. Its capacity
is two frames, including when the slice is writable. `view.slice(2, 2)`
returns `Status::InvalidArgument`, and `view.slice(3, 0)` returns a valid
empty slice. Views and slices borrow the owner for synchronous use;
discard them when the owner moves, is destroyed, or changes its frame count.

Build and run the [example](../../examples/audio_buffer_demo.cpp) and tests
from the repository root, using the
[documented toolchain](../dependency-management.md) for GoogleTest:

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/audio_buffer_demo
ctest --test-dir build --output-on-failure
```

The example prints scalar offsets `0, 1`, `2, 3`, and `4, 5`, then shows a
valid two-frame slice and an out-of-range rejection. Try changing the
layout to planar or increasing capacity while keeping three readable
frames. Compare the offsets and try slicing at the end of the readable range.
