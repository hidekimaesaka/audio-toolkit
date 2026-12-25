# Repository layout

A contributor adding a gain processor should be able to find the native
implementation once, then see which adapters and applications need changes.
This proposal groups files by component. A language-first tree would keep
Python packaging and terminal code together, but it would split the native
boundary across C and C++ and mix application behavior with adapter code.

Only create a directory when its first source, test or document lands.
The tree describes intended locations. It does not imply that any of the
planned packages already exist.

## Directory map

```text
audio-toolkit/
├── include/audio_toolkit/   Public C headers installed for native consumers
├── src/
│   ├── core/                Private C++20 engine, processors and headers
│   └── c_api/               Bridge from exported C functions to the engine
├── bindings/
│   ├── python/              pybind11 adapter and Python package files
│   ├── node/                Node-API adapter and TypeScript declarations
│   └── dotnet/              Future C# adapter using P/Invoke
├── apps/
│   ├── cli/                 Typer commands and shell output
│   ├── tui/                 Textual screens, events and terminal state
│   └── shared/              Python operations reused by both applications
├── tests/
│   ├── core/                Native processor and buffer tests
│   ├── c_api/               Tests written against installed C headers
│   ├── bindings/            Adapter tests grouped by runtime
│   ├── apps/                CLI, TUI and shared operation tests
│   └── fixtures/            Small inputs and expected results across suites
├── docs/                    Design proposals and contributor references
└── .github/                 Community templates and repository checks
```

## Boundaries

- Install only the C headers under `include/audio_toolkit/`. A native
  consumer includes them by their `audio_toolkit/` prefix. Keep `src/` off
  the public include path. Only the bridge needs access to both sides.
- Bindings call the public C API, even when the adapter is written in C++.
  The bridge translates native failures into the agreed C error contract.
  ABI versioning and exact declarations remain open in
  [issue #15](https://github.com/hidekimaesaka/audio-toolkit/issues/15).
- Both terminal applications use the Python binding. Introduce
  `apps/shared/` when both need the same operation, such as validating
  an output destination. Keep command formatting and screen state local.
- Mirror components under `tests/`, including `tests/bindings/python/`,
  `tests/bindings/node/`, `tests/apps/cli/` and `tests/apps/tui/`.
  This gives reviewers one place to compare behavior across runtimes.
  Package test commands will need to locate suites outside their packages.

## Example change — a gain processor

1. Put the processor in `src/core/processors/gain.cpp` with any private
   declarations in an adjacent `gain.hpp`. Add native cases under
   `tests/core/processors/`.
2. If the existing processing interface can select gain, reuse it. If a
   new public declaration is needed, propose it in a C header under
   `include/audio_toolkit/`, implement the bridge in `src/c_api/` and
   exercise it through `tests/c_api/`. Keep C++ types private.
3. Share a small synthetic example in `tests/fixtures/gain/`. For a linear
   gain of 2, samples `[0.25, -0.25]` should yield `[0.5, -0.5]`.
   Record the units, layout and expected values alongside the fixture.
   Test the same example in each adapter that exposes the operation.
4. For an invalid input, such as a buffer shorter than its declared
   length, check that the C boundary reports failure and each affected
   binding conveys it to its caller. Add application tests only if the
   user-facing behavior changes.

## Generated files

Use an out-of-source directory such as `build/` for generated headers,
object files, binaries and test output. Keep local dependency installations
and package artifacts out of Git. Commit reproducible fixture inputs or a
small generator with provenance and reuse terms. Generate large audio
samples during testing and keep them out of the source tree.
