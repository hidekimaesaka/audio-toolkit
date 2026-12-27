# Contributing to Audio Toolkit

Start with the [roadmap](ROADMAP.md) and the
[issue tracker](https://github.com/hidekimaesaka/audio-toolkit/issues).
A good first contribution is to explain one unfamiliar audio term with a
small example. No video or audio equipment is required.

See the [repository layout](docs/repository-layout.md) to find where a
change belongs.
Native contributors should also follow the [C++20 coding conventions](docs/cpp-conventions.md).

New contributors may find the [audio basics glossary](docs/audio-basics.md)
helpful.

## Pick a task

1. Check for an existing issue, assigned or linked pull request. Comment
   with your approach and ask about unresolved dependencies.
2. Fork the repository and create a branch from `main`.
3. Keep the change focused on the acceptance criteria. For a design issue,
   submit a document with a use case, options, trade-offs, a recommendation
   and unresolved questions. Show what happens when an operation fails.
4. Run the checks below and inspect the staged diff for personal
   information, credentials, local paths and generated files.
5. Open a pull request against `main`. Link the issue, explain what you
   verified and tell reviewers where you need feedback.

## Native build

Install CMake 3.12 or newer, vcpkg, and a C and C++ compiler. CMake 3.12 is the
minimum because it introduced the `CXX_STANDARD` value `20`; requiring that
standard prevents CMake from silently selecting an older C++ dialect. The
project enables both C and C++ for the planned public C boundary and C++20
engine. Your compiler must also support C++20.

From the repository root, configure and build out of source with the vcpkg
toolchain (see [dependency management](docs/dependency-management.md) for
bootstrap and platform details):

```sh
cmake --version
c++ --version
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
```

For a multi-configuration generator such as Visual Studio, select the
configuration when building, for example:

```sh
cmake --build build --config Release --parallel
```

Re-running the configure command should leave tracked source files unchanged.
Generated build files stay under the ignored `build/` directory. To remove
the build output and configure from scratch:

```sh
cmake -E rm -rf build
cmake -S . -B build
cmake --build build --parallel
```

At this stage, a successful build may produce no library: this issue adds
only the top-level project and language policy, with no source files or build
targets. Targets will be added with the first implementation work.

## Current checks

After staging your changes, run these commands from the repository root
with Python 3 and Git installed.

```
git diff --cached --check
python3 .github/check_docs.py
```

The script checks required documents and local inline links in tracked
Markdown files. Preview diagrams on GitHub and open external links manually.
Native configure and build commands are documented above. GoogleTest is
test-only. To build and run native tests, configure with
`-DAUDIO_TOOLKIT_BUILD_TESTS=ON`, then build and use CTest:

```sh
cmake -S . -B build -DAUDIO_TOOLKIT_BUILD_TESTS=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

CTest supports name filters with `-R`, for example
`ctest --test-dir build -R LanguageStandard --output-on-failure`. If a test
fails, rerun the named test executable from the build directory with
`--gtest_filter=SuiteName.TestName` to inspect GoogleTest output. Configure
with `-DAUDIO_TOOLKIT_BUILD_TESTS=OFF` to omit test targets and test-library
links from a consumer build. When tests are enabled, configuration/build
checks fail if no GoogleTest cases are discovered.

GitHub Actions runs the native configure, build, test-discovery, and CTest
steps on Ubuntu 24.04 (`x64-linux`), Windows Server 2025 (`x64-windows`),
and macOS 15 Intel (`x64-osx`). These are the currently tested runner/triplet
combinations; other architectures and triplets are not yet claimed.

## Community and licensing

Write public contributions in English. Use examples that you have
permission to share. By contributing, you agree to license your original
contributions under [0BSD](LICENSE). Identify any third-party material and
its terms.

Follow the [code of conduct](CODE_OF_CONDUCT.md). Report vulnerabilities
through the [security policy](SECURITY.md).
