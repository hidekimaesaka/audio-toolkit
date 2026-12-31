# Roadmap

The [milestones](https://github.com/hidekimaesaka/audio-toolkit/milestones)
group work by outcome. Dates and release versions remain open.

## 1. Project Foundation

Start with a directory proposal and a contributor-facing style guide.
Follow the layout decision with a minimal CMake configuration and vcpkg
manifest. Add GoogleTest and run the documented checks across platforms.
Documentation checks are the only automation in the initial repository.

## 2. Core Architecture

Start with the [core engine architecture](docs/core-architecture.md) while
the build work proceeds. Agree on [error](docs/error-contract.md) and
[resource lifetime](docs/resource-lifetime-contract.md) conventions,
describe [decoded formats and metadata](docs/audio-format-contract.md), then
define the [buffer contract](docs/audio-buffer-contract.md), then specify
the [processing pipeline](docs/processing-pipeline-contract.md), then define
[processor interfaces](docs/processor-contract.md) and
[effect discovery](docs/effect-discovery-contract.md). Use design examples
to expose disagreements early.

## 3. Interoperability

Map the native contracts to a [public C API and ABI policy](docs/c-api-contract.md)
and document [ownership across runtimes](docs/interoperability-ownership.md).
Review compatibility and failure cases before designing the
[pybind11 adapter](docs/python-binding-architecture.md) and
[Node-API adapter](docs/node-binding-architecture.md). Defer P/Invoke and
NuGet until the C boundary has a compatibility story.

## 4. Developer Interfaces

Use the [Python binding design](docs/python-binding-architecture.md) to plan
the [Typer CLI](docs/cli-architecture.md). Reuse the same operations for the
[Textual TUI](docs/tui-architecture.md) while defining cancellation, progress
and terminal recovery.

## 5. First Audio Processing Features

The first slice implements WAV → AudioBuffer → Gain pipeline → WAV, plus
an independent microphone capture adapter. The
[milestone 5 summary](docs/milestone-5-summary.md) links the examples,
tests, tutorials, and initial performance baseline. This is an internal C++
foundation, not a stable public ABI or a finished application.

Later work may include additional filters, source separation and model
inference. Distribution through PyPI, npm and NuGet depends on packaging,
compatibility and license checks for each platform.
