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

Map the native contracts to a C API and document ownership across runtimes.
Review compatibility and failure cases before designing the pybind11 and
Node-API adapters in parallel. Defer P/Invoke and NuGet until the C boundary
has a compatibility story.

## 4. Developer Interfaces

Use the Python design to plan Typer commands. Reuse the same operations for
Textual while defining cancellation, progress and terminal recovery.

## 5. First Audio Processing Features

This milestone is intentionally open. Choose a narrow end-to-end example
after contract review. Candidates include a gain change or a spectrum
measurement. Agree on reference inputs, numerical tolerance and performance
measurements before opening implementation work.

Later work may include additional filters, source separation and model
inference. Distribution through PyPI, npm and NuGet depends on packaging,
compatibility and license checks for each platform.
