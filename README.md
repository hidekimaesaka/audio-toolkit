# Audio Toolkit

**One native audio engine for applications written in different languages.**

Building a vocal isolation tool or adding a spectrum view to an editor often
means solving the same problems twice. Someone has to move samples across a
language boundary, agree on channel layout and keep buffers alive while the
processor works. Audio Toolkit aims to make those decisions reusable.

> **Foundation stage** · We are defining contracts and build infrastructure.
> No engine, bindings, command-line tools or installable packages exist yet.
> Development is documented publicly on YouTube. You can participate here
> without watching the series.

[Open issues](https://github.com/hidekimaesaka/audio-toolkit/issues) ·
[Roadmap](ROADMAP.md) · [Contributing](CONTRIBUTING.md) · [License](LICENSE)

## Design goals

- Keep performance-sensitive work in C++20 and measure the cost of moving
  samples between runtimes.
- Let contributors add filters, effects and spectral analysis through a
  shared processing model.
- Make ownership, errors and format support predictable across languages.
- Build toward source separation and optional model inference without making
  an AI runtime a prerequisite for basic DSP.

## Proposed architecture

Read from the application down to the native processing layer.

```mermaid
flowchart TD
    CLI["CLI · Typer"] --> PY["Python · pybind11"]
    TUI["TUI · Textual"] --> PY
    PY --> API["C API · stable ABI target"]
    JS["JavaScript / TypeScript · Node-API"] --> API
    CS["C# · P/Invoke (future)"] -.-> API
    API --> CORE["C++20 engine"]
    CORE --> IO["Audio I/O · miniaudio"]
    CORE --> DSP["DSP · effects and filters"]
    CORE --> FFT["Spectral analysis · KissFFT"]
    CORE -.-> ML["Future model inference"]
```

The C API is the proposed compatibility boundary. A pybind11 adapter can
compile as C++ and call C functions. Node-API provides a separate boundary
between Node.js and its addon. Neither mechanism automatically makes our
native ABI stable. Versioning, memory ownership and compatibility tests are
still open design work.

| Area | Planned tools |
| --- | --- |
| Native build and tests | CMake, vcpkg, GoogleTest |
| Engine | C++20, miniaudio, KissFFT |
| Language adapters | pybind11, Node-API, later P/Invoke |
| Terminal interfaces | Python with Typer and Textual |
| Future distribution | PyPI, npm, later NuGet |

## What using it could look like

These sketches illustrate user goals. The names and syntax are provisional.
There is currently nothing to install or run.

**Apply a filter from Python** (concept only)

```python
from audio_toolkit import Audio

clip = Audio.read("interview.wav")
filtered = clip.high_pass(cutoff_hz=80)
filtered.write("filtered.wav")
```

**Inspect a recording in the terminal** (concept only)

```console
audio-toolkit inspect interview.wav
```

## Roadmap

1. Establish build, dependency and test infrastructure.
2. Agree on buffers, formats, errors and processor lifetimes.
3. Define the C interface and the Python and Node.js adapters.
4. Design the command-line and interactive terminal workflows.
5. Select a first processing feature with a measurable correctness target.

See the [roadmap](ROADMAP.md) for dependencies and parallel work.

## Contribute

Audio Toolkit is built in the open. Everyone is welcome to contribute.
Pick an [available issue](https://github.com/hidekimaesaka/audio-toolkit/issues),
discuss your approach, and submit a pull request.

Read the [contribution guide](CONTRIBUTING.md) for a small first task,
the design review process and local checks.

## License

[Zero-Clause BSD (0BSD)](LICENSE) allows commercial and private use,
modification and redistribution, including in proprietary products.
See [licensing notes](docs/licensing.md) for the trade-offs and third-party
obligations.
