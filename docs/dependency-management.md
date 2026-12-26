# Native dependency management

Native dependencies are declared in the root `vcpkg.json` manifest. vcpkg's
`builtin-baseline` pins the registry snapshot so a clean checkout resolves
the same port versions instead of following a moving registry head. Installed
packages and generated manifests stay outside source control under
`vcpkg_installed/`, which is ignored by `.gitignore`.

## Tools and clean configure

Install a supported CMake and compiler, then bootstrap vcpkg from its
upstream repository. On Linux or macOS, one possible setup is:

```sh
git clone https://github.com/microsoft/vcpkg.git ../vcpkg
../vcpkg/bootstrap-vcpkg.sh -disableMetrics
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/../vcpkg/scripts/buildsystems/vcpkg.cmake" \
  -DVCPKG_MANIFEST_MODE=ON
cmake --build build --parallel
```

On Windows, use `bootstrap-vcpkg.bat` and pass the corresponding toolchain
path with Windows path syntax. The manifest is enabled automatically when
the vcpkg toolchain is active; the explicit option above makes the intended
mode clear. For multi-configuration generators, add `--config Release` to
the build command. Do not commit the vcpkg checkout, installed package tree,
or build output.

## Declared ports and features

The manifest currently declares:

| Port | Use | Features / notes |
| --- | --- | --- |
| `miniaudio` | Planned audio I/O adapter | vcpkg port 0.11.26 is header-only and installs `miniaudio.h`; it does not build a library target. The implementation must define `MINIAUDIO_IMPLEMENTATION` in exactly one translation unit. Optional codec behavior needs separate review. |
| `kissfft` | Planned spectral-analysis adapter | vcpkg port 131.2.0 builds float, double, int16, and int32 variants. OpenMP and command-line tools are not enabled; the tool feature would add libpng and is unnecessary for the library. The pinned port reports `kissfft::kissfft-float` as the float target (also confirmed by the Linux manifest install). |
| `gtest` | Native test-only dependency | vcpkg port 1.18.0 exports `GTest::gtest`, `GTest::gtest_main`, `GTest::gmock`, and `GTest::gmock_main`. The port has no `gmock` manifest feature; GoogleMock targets are included with the port. Keep all test libraries linked only to test targets, never to the consumer-facing runtime target. |

These port versions are those recorded by the pinned baseline; update the
baseline deliberately and re-check port features, exported targets, licenses,
and transitive dependencies when upgrading. The manifest records intended
dependencies, not a commitment that every planned component is already
compiled into the project.

## Baseline updates

To update the registry snapshot, select and review a vcpkg registry commit,
then replace `builtin-baseline` with its full 40-character commit ID. Run a
clean manifest configure and build on the supported triplets, inspect the
port-version changes and notices, and commit the manifest change with the
review evidence. Do not use a moving branch name as a baseline.

Useful local checks after bootstrapping vcpkg:

```sh
../vcpkg/vcpkg version
../vcpkg/vcpkg x-update-baseline --help
../vcpkg/vcpkg install --triplet x64-linux
```

`x64-linux` is an example triplet, not a claim that all platforms use the
same triplet. Use the triplet matching the compiler, architecture, and
linkage of the current build. The CMake toolchain should perform manifest
installation for the configured triplet; avoid running a second install
with mismatched settings in the same build tree.

## License review

The planned upstream terms are summarized in
[`licensing.md`](licensing.md). For each baseline update, inspect the port's
license metadata and installed `share/<port>/copyright` files, including
transitive dependencies. KissFFT is BSD-3-Clause and its required notices
must be preserved if redistributed. The miniaudio port declares `Unlicense
OR MIT-0`; choose and record the applicable terms for any distribution
review rather than assuming the repository's 0BSD license replaces them.
GoogleTest/GoogleMock are BSD-3-Clause and remain build/test-only.

Do not commit installed headers, libraries, generated package files, or
license output from `vcpkg_installed/`. A future release process should
collect notices from the exact artifacts and features it ships. No
dependency is vendored by this manifest.

## Current integration status

The manifest was resolved with vcpkg baseline
`69ec07cccbefc8b3b475a35d0c356557d9a55f58`, CMake 4.5.1 supplied by vcpkg,
and the Linux `x64-linux` triplet. The clean configure installed miniaudio
0.11.26, KissFFT 131.2.0, GoogleTest 1.18.0, and their CMake helper ports.
The repository does not yet contain native source or test targets, so this
verified configuration has no production or test target to link. Keep the
GoogleTest targets isolated and define miniaudio's implementation macro
only once when adding its adapter.
