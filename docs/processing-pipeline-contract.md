# Audio processing pipeline contract

This proposal describes how decoded blocks move through processing stages
and reach an output. It builds on the [format contract](audio-format-contract.md),
[buffer contract](audio-buffer-contract.md), [error contract](error-contract.md),
and [resource lifetime contract](resource-lifetime-contract.md). It is a
behavioral design, not an implementation or scheduler.

## Linear chain or graph

For the first file-processing workflow, use a configured linear chain:

```text
source -> [processor A] -> [processor B] -> sink
```

A chain has one ordered path, predictable state progression, and straightforward
backpressure and cleanup. Each stage's output becomes the next stage's input.
It is sufficient to express common serial effects and analysis passes.

A graph can represent branches, merges, shared analysis, and parallel paths,
but then requires explicit fan-out ownership, synchronization, buffering,
latency alignment, and failure propagation. Those costs are not justified
until a concrete feature requires branching. A future graph may be built
above compatible processor contracts; no graph serialization or scheduler
is proposed here.

## Configuration and preparation

Before processing, the caller selects an ordered list of processor
identifiers and parameter values. The pipeline validates that each processor
exists, that parameters are valid, and that adjacent format requirements are
compatible with the decoded input and requested output. It then prepares
stages in order for the agreed format and maximum block capacity. Preparation
may allocate resources but must not consume input or produce committed output.

If any stage cannot prepare, pipeline construction fails, previously
prepared stages are destroyed in reverse order, and no usable pipeline is
returned. A stage may request a conversion or buffering step only when that
behavior is explicit in the configured pipeline; implicit channel changes
or representation reinterpretation are forbidden. Exact processor
capabilities and parameter schemas are addressed by issue #11.

## Block transfer and state

Each successful source read supplies a valid input buffer and a concrete
frame count. The pipeline processes blocks in source order. A processor may
produce a different frame count only if its contract declares that behavior;
otherwise it must produce the input frame count. The sink receives only
validated output blocks in order.

The pipeline does not require every stage to work in place. Each stage
declares whether it can process in place and the formats, mutability,
aliasing, alignment, and capacity it accepts. When adjacent stages cannot
share a block safely, the pipeline provides separate storage or a documented
conversion. Reuse of storage must not violate a live view or aliasing rule.

Block sizes may vary, including a final block shorter than the configured
maximum. Every non-empty block must meet the current processor's minimum
requirements; if a stage cannot accept a short final block, the pipeline
must buffer or split/aggregate according to an explicit rule. It must not
read beyond valid frames to fill a block. Zero-frame blocks are not sent to
processors as data; end-of-stream is represented as a distinct source
result.

For two stateful stages, state advances once for every accepted block:

```text
Input block (frames n)
       |
       v
Stage A: process -> intermediate block (frames m)
       |
       v
Stage B: process -> output block (frames k)
       |
       v
Sink accepts output; then the next source block may be requested
```

Here `m` and `k` follow each stage's declared frame-count behavior. If a
stage fails after mutating its state, the pipeline does not retry that block
unless the stage contract explicitly guarantees rollback or idempotence.

## End-of-stream and output tails

When the source reports end-of-stream, the coordinator stops reading and
drains stages in order. A stage may emit zero or more tail blocks, which are
passed through all downstream stages before those downstream stages are
drained. This order preserves the chain semantics. Each stage reports when
its drain is complete and must not emit further data after that point until
reset or destruction.

For example, after the last input block, stage A emits a tail block; stage B
processes that block, then stage A reports drained. The pipeline then drains
stage B and writes its tail. The sink is finalized only after all stages
finish draining. If no stage has a tail, drain completes without extra
output. Tail sizes and latency are processor-specific and are not inferred
from the input frame count.

## Cancellation, reset, and failure cleanup

Cancellation is observed at safe points between source reads, processing
calls, and sink writes unless a later processor contract defines finer
grained cancellation. Once observed, the pipeline stops requesting input,
does not promise complete processor tails, and transitions to a terminal
cancelled state. It releases resources in reverse acquisition order after
active calls have returned. The caller must not free borrowed buffers until
the active call or cancellation completion has returned.

Reset is allowed only after a successful operation has completed or a
processor explicitly supports reset from its current state. Reset clears
per-stream state and returns the pipeline to a prepared state; it does not
change formats, parameters, or ownership. Reset after a partial failure or
cancellation is unsupported by default because processor state and output
may be incomplete. Destroy and recreate the pipeline for recovery unless
every stage explicitly guarantees a safe reset path.

On a source, processor, or sink failure, the coordinator stops the chain,
marks the operation terminal, and cleans up all acquired resources. It does
not send a failed stage's partial output downstream. Output already accepted
by the sink may remain partial and is not a successful result. A sink write
or finalization failure is reported as an I/O failure even if all processors
completed. Error categories and diagnostic lifetime follow the
[error contract](error-contract.md); destination cleanup/commit policy
remains a separate decision.

## Trace: short final block, tail, and mid-stream error

Assume a source produces one full block and then a short final block. Both
are processed in order using their actual frame counts. At end-of-stream,
stage A emits a tail, which passes through stage B, and then stage B emits
its own tail. The sink writes each accepted block and finalizes only after
both stages drain.

If stage B instead fails on the short final block, the pipeline marks the
operation failed, does not forward any partial output from that failed call,
and does not drain as if processing had succeeded. Previously accepted
sink output may remain partial. Stage state, buffers, and I/O resources are
released in reverse acquisition order. The returned error includes the
stage context when available; the operation cannot be retried in place
unless both stage and pipeline contracts later define rollback semantics.

## Contract decisions and remaining questions

This pipeline requires processor contracts to define preparation, accepted
formats/layouts, in-place capability, frame-count behavior, state
advancement on failure, drain output, reset eligibility, and thread safety.
Those details belong to issue #11. Buffer validity, capacity, aliasing, and
ownership follow issues #8 and #14. Error values and diagnostics follow
issue #13. Questions still open include exact block sizing, latency
reporting, whether output files are committed atomically, and whether a
future streaming mode needs push-driven backpressure. This proposal does
not implement live I/O, a scheduler, or graph execution.
