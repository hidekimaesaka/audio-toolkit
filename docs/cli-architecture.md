# Command-line interface architecture

This proposal describes a Typer CLI layered over shared Python operations
and the Python binding. Commands do not implement audio processing or call
the native C API directly. Paths, overwrite policy, streams, progress, and
exit behavior are explicit so shell scripts receive predictable results.

## Layers and command shape

```text
Typer command parsing and terminal presentation
                    |
        shared Python operations
                    |
        Python binding package
                    |
              public C API
```

Potential command groups:

- `inspect INPUT`: read and report decoded format/metadata.
- `process INPUT OUTPUT --effect ID [--option NAME=VALUE]...`: process one
  file through a selected effect chain.

These names and options are proposals. Do not advertise codecs, effects, or
operations until the engine supports them. Keep shared validation and
processing orchestration in Python operations so the TUI can reuse it;
Typer owns command parsing, help, terminal formatting, and CLI-specific
input/output behavior.

## Proposed help output

```text
$ audio-toolkit --help
Usage: audio-toolkit [OPTIONS] COMMAND [ARGS]...

Commands:
  inspect  Inspect decoded audio metadata.
  process  Process an input file to a new output file.
```

```text
$ audio-toolkit process --help
Usage: audio-toolkit process [OPTIONS] INPUT OUTPUT

Options:
  --effect TEXT       Registered effect identifier (repeatable).
  --overwrite         Replace an existing output after confirmation/policy.
  --quiet             Suppress progress; errors still go to stderr.
  --json              Emit machine-readable result data to stdout.
  --help              Show this message and exit.
```

Actual effects, formats, options, and output schema remain dependent on the
engine contracts. Help must explain path behavior, defaults, and whether a
command can prompt.

## Output streams and exit codes

Use stdout for requested result data: human-readable inspection output or
JSON when `--json` is selected. Use stderr for progress, warnings, and
diagnostics so `command > result.json` remains valid. Quiet mode suppresses
progress, not failure diagnostics. When stdout is not a terminal, default
to concise non-color output and never prompt. Color and animation are
presentation only and must not carry the sole meaning of a status.

Proposed exit mapping:

| Exit code | Category | Example |
| ---: | --- | --- |
| 0 | Success | Inspect or process completed and output was finalized. |
| 2 | CLI usage / invalid argument | Missing path, invalid option, malformed parameter. |
| 3 | Unsupported input or effect | Format or registered effect unavailable. |
| 4 | I/O failure | Input read, output write, or finalization failed. |
| 5 | Resource failure | Allocation or required resource unavailable. |
| 6 | Cancelled | User interruption or explicit cancellation. |
| 1 | Internal/unknown failure | Unexpected error with a diagnostic. |

The mapping is stable for scripting once adopted. The CLI must not expose
raw native numeric statuses as shell exit codes; include them in diagnostic
or JSON detail when useful.

## Proposed transcripts

Successful inspection (proposal):

```text
$ audio-toolkit inspect input.wav
Sample rate: 48000 Hz
Channels: 2 (left, right)
Frames: 96000
Duration: 2.000 s
```

Invalid input (proposal; stdout remains empty):

```text
$ audio-toolkit process missing.wav out.wav --effect gain
error: cannot read 'missing.wav': file does not exist
$ echo $?
4
```

If stdout is piped or JSON is requested, diagnostics and progress remain on
stderr. Do not print banners or progress lines into machine-readable stdout.

## Path validation and output safety

Validate that the input can be opened before beginning expensive processing.
Resolve and compare input/output identities where possible; reject using the
same file as input and output unless an operation has an explicit safe
atomic-replacement design. Do not follow a path check with an unsafe
assumption that the destination remains unchanged; the I/O layer must still
handle races and permission failures.

If output exists, refuse by default. `--overwrite` is explicit consent and
must not silently truncate the destination at command startup. Prefer
writing to a temporary file in the destination directory, then atomically
replacing the destination after successful processing and close. If atomic
replacement is unsupported, fail clearly or require a separately documented
policy. Never delete a pre-existing output on failure. A partial temporary
file is removed when safe; if cleanup fails, report its path on stderr.

For non-interactive use, do not prompt. Without `--overwrite`, return a
clear existing-destination error. With it, use the same safe replacement
policy as interactive mode. Validate parent directories and permissions but
let the actual open/rename operation remain authoritative against races.

## Progress, quiet mode, and interruption

Show progress on stderr only when stderr is a terminal and the operation
can estimate progress. For unknown-length streams, use indeterminate status
or omit progress; do not invent percentages. `--quiet` disables progress
output. A `SIGINT` requests cancellation through shared operations, waits
for native work and resource cleanup to complete, and returns exit code 6.
If the underlying operation cannot cancel safely, finish cleanup before
exiting and report that cancellation was delayed. A second interrupt may
use the platform's normal forced-termination behavior but must not be
presented as a clean cancellation.

## Test strategy

Use synthetic inputs and a fake/injected operations layer for CLI tests; do
not require real audio devices or large media. Cover:

- help and option parsing, valid and invalid paths, and malformed effect
  parameters;
- success and each error category mapped to the documented exit code;
- stdout/stderr separation, JSON purity, quiet mode, non-terminal behavior,
  and color-disabled output;
- existing destinations, explicit overwrite, same input/output path,
  write failure, finalization failure, and cleanup of temporary output;
- interruption during work, cancellation completion, and terminal exit
  status;
- no prompts under redirected stdin/stdout and reproducible transcripts.

Test operations separately from Typer formatting so TUI users can share
those operations without inheriting CLI stream behavior.
