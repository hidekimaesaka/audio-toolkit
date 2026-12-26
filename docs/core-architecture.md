# Core engine architecture

This proposal places reusable audio work in one C++20 engine. Runtime
adapters and user interfaces stay outside the engine, and the proposed C API
is the boundary between the engine and language-specific code. The diagram
shows responsibilities, not a set of implemented modules or frozen APIs.

## Components and dependencies

```mermaid
flowchart LR
    APP["Applications and language adapters"] --> CAPI["C API bridge"]
    CAPI --> CORE["C++20 engine orchestration"]
    CORE --> SOURCE["Source and decode adapter"]
    SOURCE --> MA["miniaudio"]
    CORE --> BUFFER["Audio data and buffer contracts"]
    CORE --> PROC["Processing pipeline and processors"]
    CORE --> ANALYSIS["Analysis services"]
    ANALYSIS --> FFT["KissFFT adapter"]
    PROC --> BUFFER
    SOURCE --> BUFFER
    BUFFER --> SINK["Output and encode adapter"]
    SINK --> MA
    CORE -. "optional future capability" .-> INFER["Inference adapter"]
    INFER -. "optional model runtime" .-> MODEL["External inference runtime"]
```

- **Applications and language adapters** translate Python, Node.js, or
  other caller concepts into the public C contract. They do not pass
  runtime-owned objects into private engine code.
- **The C API bridge** validates public descriptors, translates statuses,
  and calls the engine. The bridge must not allow a C++ exception to cross
  the C boundary. Exact declarations and ABI policy remain for issue #15.
- **Engine orchestration** coordinates input, buffers, processing, analysis,
  and output. It owns the use-case flow, rather than file-format details or
  terminal behavior.
- **Source/decode and output/encode adapters** isolate file and codec
  behavior. miniaudio is a candidate dependency behind these seams; the
  engine should not expose its types as public contracts. Whether one
  dependency can serve every required format remains open.
- **Audio data and buffer contracts** carry decoded samples plus format and
  frame metadata between components. Their layout, ownership, stride, and
  validity rules are specified separately in issues #8, #9, and #14.
- **Processing pipeline and processors** transform blocks according to
  agreed processor contracts. They should not depend on Python, Node.js, or
  a particular file container.
- **Analysis services** expose measurements such as spectra to the engine
  and processors. KissFFT is a candidate implementation detail behind an
  analysis adapter, not a required dependency of every processing path.
- **Inference** is an optional future capability behind its own adapter.
  Basic decoding, processing, and analysis must not require an inference
  runtime or model download.

Arrows indicate which component calls or uses another. In particular,
third-party libraries sit behind adapters, and runtime-specific code only
enters through the C API bridge. This keeps dependency changes and future
language bindings from leaking into core processing contracts.

## File-processing flow

For a bounded file-processing operation, a pull model is the initial
recommendation: the coordinator asks the source for the next block, submits
it to the configured processing stages, and writes produced output before
requesting more input. This gives the coordinator a natural place to manage
backpressure, cancellation, and a final partial block without requiring a
real-time callback.

1. The caller supplies input and output descriptions through the C API.
   The bridge validates their basic structure and asks the engine to create
   the operation.
2. The engine creates the source and output adapters and prepares the
   requested processing stages for the decoded format. No input block is
   processed until preparation succeeds.
3. The coordinator pulls a block from the source. The source reports the
   block's frame count and format using the buffer contract; it does not
   expose a miniaudio object to processors.
4. The coordinator passes the block through the ordered processors. An
   analysis request can consume the relevant block or processed output
   through the analysis service, without making KissFFT types part of the
   processor contract.
5. The output adapter accepts produced blocks. At end of input, the
   coordinator asks stateful stages to drain any documented tail, writes
   that output, then closes resources and returns completion status.

An initialization failure (for example, an unsupported format or failure
to open the destination) stops the operation before processing begins. The
component that acquired each resource releases it on failure, and cleanup
continues for resources already created. The engine returns a categorized
failure through the C bridge; the bridge turns it into the agreed C status
and diagnostic form. No partially initialized operation is returned as
usable. Error categories, diagnostic lifetime, and partial-output policy
remain to be specified in issue #13 and the C API proposal.

## Pull and push trade-offs

| Model | Benefits for this project | Costs and open questions |
| --- | --- | --- |
| Pull (recommended first for files) | The coordinator controls read, processing, write, cancellation, and bounded in-flight work. End-of-input and short final blocks are explicit. | A blocking source or sink can block the caller thread. Asynchronous I/O and scheduling would need an explicit design if required. |
| Push | Fits callback-driven capture or live streams where a producer supplies each block. | Requires defined queue capacity, overflow/backpressure behavior, callback lifetime, and shutdown synchronization. Those concerns are not needed to establish file processing. |

This recommendation is for an initial file workflow, not a promise that the
engine is real-time safe. The first design assumes a single operation is
coordinated serially by its caller thread; independent operations may run
concurrently only when their resources do not overlap. No processor,
buffer, or handle is assumed safe for concurrent access unless its contract
explicitly says so. Audio callback behavior, internal worker threads, and
thread-affinity requirements remain open. In particular, no allocation,
blocking, or lock-free guarantee is made for a real-time callback.

## Follow-up contracts and deferred decisions

- **Formats and metadata (#9):** sample representation, channel order,
  rate, frame count, unknown lengths, and validation.
- **Ownership and lifetime (#14):** who owns engine, source, processor,
  buffer, and scratch resources; how failure and cancellation unwind them.
- **Errors (#13):** status categories, diagnostics, retryability, and
  whether output produced before a processing failure is usable.
- **Buffers (#8):** layout, strides, capacity, mutability, aliasing, and
  overflow-safe size calculations.
- **Pipeline (#10) and processor interfaces (#11):** block-size changes,
  format negotiation, processor preparation, state, reset, drain, and
  partial failure behavior.
- **C boundary (#15):** public descriptors, handle lifecycle, versioning,
  and compatibility policy.
- **Dependencies:** verify miniaudio and KissFFT versions, configuration,
  licensing, and the exact responsibilities of each adapter when dependency
  management is addressed. No dynamic plugin or external code loading is
  proposed here.

These decisions should be resolved in their focused contract issues before
implementation relies on them. This proposal intentionally does not define
C++ classes, select a DSP algorithm, commit to a codec list, or promise
real-time operation.
