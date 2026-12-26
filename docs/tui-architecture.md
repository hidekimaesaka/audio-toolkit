# Textual terminal interface architecture

This proposal describes a keyboard-first Textual application over the same
shared Python operations used by the [CLI](cli-architecture.md). The TUI
owns navigation, screen state, terminal rendering, and event handling. It
does not call the native C API directly, implement DSP, or duplicate
operation validation.

## Layering and shared operations

```text
Textual screens, widgets, key bindings, and terminal restoration
                           |
               shared Python operations
                           |
                Python binding package
                           |
                     public C API
```

Shared operations own input validation, inspection, processing invocation,
status conversion, cancellation coordination, and resource cleanup. The
CLI chooses argument parsing, stdout/stderr, and exit codes. The TUI chooses
screen state, focus, progress presentation, and keyboard interaction. Both
call the same operations API and receive structured progress/results/errors.

## Text wireframe

```text
+--------------------------------------------------------------+
| Audio Toolkit                         Input: interview.wav    |
+--------------------------------------------------------------+
| 1. Select input  >  2. Inspect  >  3. Configure  >  4. Run   |
+--------------------------------------------------------------+
| Input                                                       |
| Path: [ /home/user/interview.wav                         ]   |
| [Browse] [Inspect]                                            |
|                                                              |
| Format: 48,000 Hz · 2 channels · duration 03:24              |
| Output: [ /home/user/interview-processed.wav             ]   |
| Effect: [ gain v ]   Option: [ linear gain: 0.8           ]   |
+--------------------------------------------------------------+
| Status: Ready                                                |
| [Run] [Cancel disabled] [Close]                               |
+--------------------------------------------------------------+
| Tab: next control  Enter: activate  Esc: back/cancel  ?: help |
+--------------------------------------------------------------+
```

On terminals too small to fit the full layout, collapse the step bar and
show one focused screen at a time. Keep essential status and action controls
visible; scrolling must not hide an active cancellation control. Do not
require mouse input.

## Workflow and state diagram

```text
Start
  -> SelectInput
      -> Inspecting -> ReadyToConfigure
      -> RecoverableInputError -> SelectInput
  -> ConfigureOutputAndEffects
      -> ReadyToRun
      -> ValidationError -> ConfigureOutputAndEffects
  -> Running
      -> Progress (remains Running)
      -> Cancelling -> Cancelled -> ReadyToRun or SelectInput
      -> RecoverableRunError -> ReviewOutput -> ReadyToRun
      -> Completed -> ReviewResult
  -> ExitRequested
      -> Cleanup (close operation/engine, stop workers)
      -> RestoreTerminal -> Exit
```

Invalid transitions are disabled in the UI and still rejected by the shared
operation layer. For example, Run is unavailable while inspection is active,
and closing the app during processing initiates cancellation and cleanup
before terminal restoration. Errors retain enough context to let the user
correct a path or option without restarting the entire application.

## Navigation and accessibility

Use Tab/Shift-Tab to move focus, Enter/Space to activate, arrow keys for
lists and menus, and Escape to back out or request cancellation. Provide a
visible help screen with all bindings and a quit action. Every action must
be reachable without a mouse. Focus order follows the workflow and returns
to the triggering control after a dialog closes.

Do not encode state by color alone. Pair colors with text labels and
distinctive symbols; support reduced/no-color terminals. Provide a
high-contrast-friendly layout, readable labels, and a text status summary
that screen readers can discover. On small terminals, avoid clipping
critical errors or cancellation actions; permit scrolling and simplify
decorative elements on resize.

## Workers, progress, and cancellation

Long-running shared operations must not execute on Textual's event loop.
Use a worker strategy that keeps rendering and keyboard handling responsive
while invoking the shared Python operations. Worker callbacks publish
structured progress through a thread-safe/async-safe channel and update
widgets on the UI thread only. Do not call Textual widgets from a native or
worker thread.

Cancellation moves the UI to `Cancelling`, disables duplicate Run requests,
and requests cancellation from the operation. Keep the screen responsive
and show that cleanup is underway. Do not release buffers, close the engine,
or restore the terminal until the worker confirms native access and
callbacks have stopped. Then show a cancelled result and allow retry or
exit. Unknown-duration work uses indeterminate progress rather than a fake
percentage.

## Failure recovery and terminal restoration

Validation errors remain on the relevant input/configuration screen with a
clear message and focused correction path. A processing failure reports
whether output is partial or committed, based on the shared operation
result; it must not label a partial file as successful. Offer return to
configuration or exit after resources are cleaned up.

On normal exit, cancellation, unhandled exception, and terminal resize,
restore terminal modes and cursor state through Textual's lifecycle cleanup.
Register cleanup at application/worker boundaries and make it idempotent.
Do not swallow the original failure if terminal restoration also fails;
preserve both diagnostics where possible. A small-terminal resize should
reflow or simplify the interface without losing operation state.

## Test strategy

Use a fake shared-operations implementation for deterministic UI tests and
synthetic data. Cover:

- navigation from input selection through inspect, configure, process,
  result review, and exit;
- keyboard-only operation, focus order, help, small terminal dimensions,
  resize during every workflow state, and no-color cues;
- progress updates without blocking input, unknown-duration progress, and
  cancellation before/during/after work;
- recoverable inspection/configuration errors, processing failure, partial
  output messaging, and retry behavior;
- closing during work waits for worker/native cleanup and restores terminal
  state; injected exceptions still run restoration;
- worker callbacks never mutate widgets off the UI thread and no callback
  arrives after close;
- terminal restoration after normal exit, cancellation, resize, and failure.

Textual API choices and exact worker primitives remain implementation
decisions. This proposal excludes playback, web views, and native desktop
applications.
