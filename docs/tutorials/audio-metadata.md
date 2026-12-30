# Audio metadata types

`AudioFormat` describes decoded samples: the sample rate in frames per
second, the number of channels in each frame, the scalar sample
representation, and an optional ordered channel map. It does not describe a
file container or encoded source bytes.

Include `core/audio_format.hpp` and construct a format directly:

```cpp
#include "core/audio_format.hpp"

#include <optional>
#include <vector>

const audio_toolkit::AudioFormat mono{
    44100,
    1,
    audio_toolkit::SampleRepresentation::Float32,
    std::nullopt,
};

const audio_toolkit::AudioFormat stereo{
    48000,
    2,
    audio_toolkit::SampleRepresentation::Signed16,
    std::vector<audio_toolkit::ChannelId>{
        audio_toolkit::ChannelId::FrontLeft,
        audio_toolkit::ChannelId::FrontRight,
    },
};
```

The absent mono map above means the speaker identity is unknown. Channel
count alone does not imply a speaker order. When a map is supplied, it must
contain exactly one distinct, valid identifier per channel.

Call `validate()` before using a descriptor. It returns `Status::Ok` for a
valid format, `Status::InvalidArgument` for zero required fields or an
invalid channel map, and `Status::UnsupportedFormat` for an unrecognized
sample representation. For example, a zero sample rate is rejected:

```cpp
const audio_toolkit::AudioFormat invalid{
    0,
    2,
    audio_toolkit::SampleRepresentation::Float32,
    std::nullopt,
};
assert(invalid.validate() == audio_toolkit::Status::InvalidArgument);
```

To build and run the demonstration and tests, use the
[vcpkg toolchain](../dependency-management.md):

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/metadata_formats
ctest --test-dir build --output-on-failure
```

The example prints valid mono and stereo descriptors and confirms that zero
sample rate is rejected. Try changing the rate, channel count,
representation, or explicit map to see how validation responds.
