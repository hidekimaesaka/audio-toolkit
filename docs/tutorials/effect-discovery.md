# Discover built-in effects

The core builds an immutable registry explicitly; it does not scan files,
load plugins, or construct processors while listing descriptors. Keep the
registry alive while using borrowed descriptors. Concurrent read-only lookups
are safe; processor instances still require serialized calls.

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON -DAUDIO_TOOLKIT_BUILD_EXAMPLES=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
./build/examples/effect_discovery
ctest --test-dir build --output-on-failure
```

The example lists `gain`, its schema version and its finite double parameter
`linear_gain` (0 through 16, default 1), creates and prepares it at 0.5, and
reports `delay` as an unknown effect. Linear gain scales amplitude: 0.5
halves each finite sample; it is not measured in decibels. For more on
processing and clipping, see [Apply linear gain](apply-gain.md).

Discovery returns metadata only. Creation validates parameter names, duplicate
values, finiteness and ranges before allocating the processor. Pass the
returned `parameters` unchanged to `prepare`, or into the corresponding
`PipelineStage`; preparation then checks the actual format and block size.
Missing values use their documented defaults. The created processor starts in
the Created state, not Prepared.

Identifiers are case-sensitive ASCII keys matching `[a-z][a-z0-9_]*`.
Try `Gain` (invalid identifier), `delay` (valid but unknown), or values -1,
17 and NaN (invalid arguments). Creation failures return no processor.
Descriptor schema versions describe metadata, not a stable C++ ABI.
