# Audio processor and effect contract

This proposal defines the smallest lifecycle that supports both stateless
gain and a stateful delay, while fitting the [pipeline contract](processing-pipeline-contract.md),
[buffer contract](audio-buffer-contract.md), and
[resource lifetime contract](resource-lifetime-contract.md). It is
illustrative, not a compilable C++ interface or stable binary ABI.

## Lifecycle

Each processor instance follows this lifecycle:

```text
Created -> Prepared -> Processing -> Draining -> Completed
                      |              |
                      +-> Failed <---+
                      +-> Cancelled
```

- **Create:** resolve an effect identifier and construct private state.
- **Prepare:** validate parameters and input format, then allocate any
  required state for the declared maximum block capacity. No audio is
  consumed and no output is produced.
- **Process:** accept one valid block and produce output according to the
  declared frame-count and aliasing capabilities.
- **Drain:** after end-of-stream, emit any documented tail until complete.
  Stateless effects may report immediately drained.
- **Reset:** clear stream state and return to prepared only when the effect
  explicitly supports reset from its current terminal state.
- **Destroy:** release owned state. Destruction is valid from any state and
  must not throw.

A failed prepare does not leave a usable instance. A processing failure
makes the instance failed unless its contract guarantees the call had no
state or output side effects. Failed and cancelled instances cannot be
reused by default; create a fresh instance. Exact reset support is
effect-specific.

## Required capability descriptor

Each discoverable processor exposes metadata sufficient for validation
before processing:

- stable effect identifier and human-readable name;
- supported input scalar representations, channel layouts, sample-rate
  constraints, and minimum/maximum block sizes;
- output format and frame-count behavior (same as input, bounded change,
  or variable with explicit reporting);
- in-place support (none, exact same-range, or a narrowly specified overlap
  rule), required alignment, and whether internal buffering is used;
- parameter descriptors including identifier, type, units, valid range or
  choices, default, and whether the parameter may change while processing;
- whether the effect is stateful, can drain a tail, supports reset, and is
  safe for concurrent instances or calls.

Capabilities are descriptive and must agree with runtime validation.
Unknown or unsupported fields are not silently interpreted as permissive.
The pipeline rejects an incompatible format or parameter before consuming
input. Exact descriptor representation is left to discovery and C API
proposals (#12 and #15).

## Illustrative pseudocode

### Stateless gain

```text
gain = create("gain")
gain.prepare(format = float32, channels = 2, max_frames = 1024,
            parameters = { linear_gain: 0.5 })

for each input block:
    output = gain.process(input_block, output_buffer)
    sink.write(output)

gain.drain()       # reports complete; no tail for this effect
gain.destroy()
```

For this stateless effect, each output frame corresponds to the same input
frame. It can declare exact in-place processing if its implementation
supports reading and writing the same scalar range safely. The parameter
`linear_gain` must be finite and within the descriptor's declared range.
Changing it between blocks is allowed only if the descriptor marks it as a
block-boundary parameter; a change during a process call is not allowed.

### Stateful delay

```text
delay = create("delay")
delay.prepare(format = float32, channels = 2, max_frames = 1024,
              parameters = { delay_frames: 2400, feedback: 0.2 })

for each input block:
    output = delay.process(input_block, output_buffer)
    sink.write(output)

while delay.drain() returns a tail block:
    sink.write(tail_block)

delay.reset()     # only after successful completion, if capability says so
delay.destroy()
```

The delay owns its history storage for the prepared operation lifetime and
does not retain the caller's input block. The exact frame-count and tail
semantics must be declared; for a simple delay that preserves one output
frame per input frame, the delayed tail is emitted during drain and its
maximum length is bounded by the configured delay. Feedback and delay
parameters are validated at prepare. If a parameter is mutable at block
boundaries, its update must be serialized with processing and must define
how existing history is affected.

## Calls and expected outcomes

| Call or condition | Expected behavior |
| --- | --- |
| `prepare` with supported format and valid parameters | Enters prepared state; reports capabilities and required capacity. |
| `prepare` with unsupported layout or representation | Fails with an unsupported-format result; consumes no input and leaves no usable prepared instance. |
| `prepare` with invalid parameter or block capacity | Fails with invalid-argument status. |
| `process` before prepare, after drain, or after terminal failure | Returns a state/invalid-operation failure and does not access buffers. |
| `process` with a block larger than prepared capacity or invalid view | Fails before reading or writing outside the valid range. |
| `process` with unsupported aliasing or mutability | Fails validation; the pipeline may instead provide separate compatible storage. |
| `process` succeeds | Reports actual output frame count and format; no output outside the declared writable range is touched. |
| `process` fails after partial state/output mutation | Instance becomes failed unless rollback is guaranteed; partial output is not sent downstream. |
| `drain` on a prepared stateful processor | Emits zero or more bounded tail blocks, then reports complete. |
| `reset` after successful completion when supported | Clears history and returns to prepared with the same format and parameters. |
| `reset` after failure/cancellation or when unsupported | Returns a state error; caller destroys and recreates the instance. |
| Reuse of one instance in another pipeline concurrently | Forbidden unless the capability explicitly declares that usage safe. |

## Parameters, thread safety, and bypass

Parameter values are validated before preparation and cannot change during
a process call. A descriptor must say whether each parameter is immutable
after prepare or may be updated at block boundaries. Updates are serialized
with process and drain calls by default. Automation at sample granularity,
lock-free updates, and concurrent mutation are not implied.

An instance is not thread-safe by default. Calls on one instance are
serialized; separate instances may run concurrently only when their
dependencies and effect descriptor permit it. No operation is assumed safe
inside a real-time callback. In particular, prepare, allocation, blocking,
and destroy stay outside such callbacks unless a future contract proves
otherwise.

Bypass is an explicit pipeline decision, not an implicit processor mode.
When bypassed, the pipeline forwards input only if its format, frame count,
and ownership meet the downstream contract. A stateful processor's bypass
must specify whether its state freezes, advances with input, or resets;
there is no universal behavior. Until defined for an effect, do not bypass
an already prepared stateful instance mid-stream.

## Relationship to pipeline and ownership

The pipeline owns each processor instance from creation through drain or
abort. A processor borrows input and output views only for each documented
call and may retain only state it owns. Internal history and scratch memory
are processor-owned RAII resources; caller buffers are never freed by the
processor. The pipeline validates format, capacity, aliasing, and ordered
state transitions and ensures no live view outlasts its buffer owner.

Normal completion drains stages in pipeline order before destruction.
Cancellation and failure stop new calls, wait for active calls to return,
then destroy instances and their state. A failed processor's partial output
is not forwarded. The error contract (#13) determines statuses and
diagnostics; public C declarations and ABI compatibility remain issue #15.

Polymorphic C++ interfaces offer straightforward extension and virtual
dispatch but are private implementation details and must not cross the
public C boundary. A tagged function table or type-erased value can reduce
virtual dispatch or simplify some wrappers, but adds manual lifecycle and
dispatch complexity. Prefer the clearest private C++ representation after
measurement; do not treat C++ object layout as a stable cross-library ABI.

This proposal does not define compilable classes, built-in effects,
external plugin loading, or a stable C++ binary interface.
