# Licensing decisions

Audio Toolkit uses [0BSD](../LICENSE) for original contributions.
[BSD Zero Clause](https://spdx.org/licenses/0BSD.html), often written
BSD-0-Clause, and [Zero-Clause BSD](https://opensource.org/license/0bsd)
refer to the same choice here. Use the SPDX identifier `0BSD`.

## Why this license?

All three choices allow commercial and private use, changes, redistribution
and inclusion in proprietary applications.

| License | What matters to integrators |
| --- | --- |
| 0BSD | No requirement to carry an attribution or license notice forward. |
| [MIT](https://opensource.org/license/mit) | Retain copyright and permission notices in copies or substantial portions. |
| [Apache 2.0](https://www.apache.org/licenses/LICENSE-2.0) | Explicit contributor patent grant with termination provisions. Include the license, mark modified files and preserve applicable notices, including relevant NOTICE material. |

We prioritize minimal redistribution conditions for embedded use. 0BSD
has no express patent grant. Teams that need patent assurances should
evaluate that separately.

## Planned components

This is a preliminary review of upstream terms. No dependency is bundled.
The licenses below can coexist with 0BSD when their own conditions are met.
Applying 0BSD to this project does not relicense someone else's work.

| Component | Upstream terms and packaging implications |
| --- | --- |
| [miniaudio](https://raw.githubusercontent.com/mackron/miniaudio/master/LICENSE) | Public domain dedication or MIT No Attribution. The latter avoids relying on a public domain dedication. Review optional codecs separately. |
| [KissFFT](https://raw.githubusercontent.com/mborgerding/kissfft/master/COPYING) | BSD-3-Clause. Keep the required notices in source and binary distributions. |
| [pybind11](https://raw.githubusercontent.com/pybind/pybind11/master/LICENSE) | BSD-3-Clause. Account for compiled header code in wheels. |
| [Node.js](https://raw.githubusercontent.com/nodejs/node/main/LICENSE) | MIT for Node.js itself, with separately licensed components. Check the actual Node-API headers and any bundled runtime. |
| [Typer](https://raw.githubusercontent.com/fastapi/typer/master/LICENSE) and [Textual](https://raw.githubusercontent.com/Textualize/textual/main/LICENSE) | MIT. Preserve notices when redistributing copies. |
| [GoogleTest](https://raw.githubusercontent.com/google/googletest/main/LICENSE) and [CMake](https://raw.githubusercontent.com/Kitware/CMake/master/LICENSE.rst) | BSD-3-Clause. Intended for testing and building. Check bundled components if shipping the tools. |
| [vcpkg](https://raw.githubusercontent.com/microsoft/vcpkg/master/LICENSE.txt) | MIT for the tool. Ports retain their own licenses. |

BSD-3-Clause also prohibits using contributor or copyright holder names
for endorsement without permission. P/Invoke is an interop mechanism.
Review the chosen .NET runtime and package contents before distributing C#.

For each release, inventory pinned versions, enabled features, transitive
dependencies, runtime libraries and any models or datasets. Collect required
license texts and notices for each artifact and check the actual archive.
