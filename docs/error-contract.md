# Error and status contract

This proposal defines how failures travel through the native engine and
become actionable to callers. The engine may use C++ exceptions internally
for exceptional failures, but its public C entry points return explicit
status values and never allow a C++ exception to cross the boundary.
Exact numeric ABI values and declarations remain for issue #15.

## Error categories

| Category | Example | Retryable? | Caller recovery | Proposed status mapping |
| --- | --- | --- | --- | --- |
| Invalid argument or descriptor | Zero sample rate, invalid channel map, null required pointer | No, until input is corrected | Correct the descriptor and retry | `INVALID_ARGUMENT` |
| Unsupported format or capability | Decoder returns a scalar representation the operation cannot consume | Usually no for the same request; yes after selecting a supported format or conversion | Choose a supported representation or configure an allowed conversion | `UNSUPPORTED_FORMAT` |
| Resource unavailable | Allocation fails or a required system resource cannot be acquired | Possibly; depends on cause | Release resources or reduce work; retry only when the cause may have cleared | `RESOURCE_EXHAUSTED` |
| I/O failure | Read fails, destination cannot be written, or close/flush fails | Possibly; never assume retry is safe after partial output | Check the diagnostic and destination state; reopen or choose a different destination | `IO_ERROR` |
| Cancelled | Caller requested cancellation at a safe point | Not an error to retry automatically | Start a new operation if desired | `CANCELLED` |
| End of stream | Source has no more frames | No; normal terminal condition | Drain processors and finish output | `END_OF_STREAM` or successful completion with an explicit end flag; the API must choose one consistent form |
| Internal failure | Broken invariant or unexpected exception | Not without investigation | Stop using the failed operation and report diagnostics | `INTERNAL_ERROR` |
| Unknown/future status | New status received by an older client | Unknown | Preserve raw numeric value where possible; treat as failure and avoid assuming output validity | `UNKNOWN_ERROR` in adapters, retaining the raw code |

Retryability is guidance, not an automatic retry policy. Operations with
side effects, especially writes, must not be retried unless the operation
contract identifies a safe retry point. End-of-stream is a normal control
result and must not be reported as an I/O or internal failure.

## C++ implementation and C boundary

Inside C++20, ordinary validation and expected operational outcomes should
be represented as explicit result/status values. Exceptions may be used for
unexpected failures or failures in code that naturally throws, but they
must be caught before returning from every exported C entry point. Catch
allocation failures and all other exceptions at the bridge, map them to a
stable category, and do not let exception text or C++ types become ABI.

The C bridge validates descriptors before dereferencing caller pointers,
invokes the engine, writes a status, and fills diagnostic storage only when
the caller provided valid output locations. If recording a detailed message
would itself allocate and fail, return the primary status using a
non-allocating fallback path; the failure to format a diagnostic must not
turn a known error into success or allow an exception to escape.

Thread-local last-error state is convenient for simple calls but ambiguous
when calls are nested, callbacks re-enter the API, or a result is consumed
on another thread. Prefer diagnostics attached to the result or operation
and explicitly passed through the API. If thread-local state is ultimately
needed for compatibility, specify that it is per-thread, overwritten by
the next API call on that thread, and not valid across thread handoff. The
specific C representation and lifetime are deferred to issue #15.

## Failure traces

### Failed read

1. The source adapter reports a read failure and any native diagnostic it
   can safely provide.
2. The engine stops requesting input, marks the operation failed, and
   begins orderly cleanup. It does not treat the failure as end-of-stream.
3. The bridge maps the failure to `IO_ERROR`, associates the diagnostic
   with the operation/result, and returns without exposing C++ exceptions.
4. The caller inspects the status and diagnostic. Output already written
   is not presumed complete or valid; the operation reports its partial
   output state according to the output policy below.

### Allocation failure

1. An allocation operation fails while preparing an operation or block.
2. RAII owners release resources already acquired in reverse acquisition
   order. Cleanup must not require a new allocation in order to make
   progress.
3. The engine reports `RESOURCE_EXHAUSTED`; the C bridge catches any
   allocation exception and uses a static or otherwise non-allocating
   diagnostic fallback if needed.
4. The caller must not use an operation handle that failed construction.
   For an established operation, the operation becomes terminal unless a
   specific processor contract guarantees safe recovery.

## Diagnostic lifetime and contents

Diagnostics should contain a stable category/status, a human-readable
message suitable for logs, and optional component or source context. They
must not contain secrets, untrusted format strings, or unchecked raw input.
Messages may evolve; clients should branch on status categories rather
than parse text.

An operation/result owns its diagnostic until the next operation state
change or explicit release, according to the eventual C API. A borrowed
message view is valid only for that documented interval. A caller that
needs a longer lifetime copies the message. No diagnostic pointer remains
valid merely because the caller still has an engine handle. Exact fields,
storage, and release operation remain open for issue #15.

## Partial output validity

Successful completion means the output adapter finished and closed the
requested output successfully. A failure after output has begun means the
destination may contain partial data; it is not valid as a completed result
unless the operation explicitly reports a committed result. The status
must distinguish this from an untouched destination when the implementation
can determine that safely. Policy for deleting, retaining, or atomically
replacing partial destination files is deferred to the pipeline and CLI
contracts (#10 and #19).

After cancellation, output is partial unless the operation reached its
normal completion/commit point before cancellation took effect. After
end-of-stream, processors drain their documented tails and output is
successful only if drain, write, and close all succeed. A close/flush
failure overrides apparent successful processing with `IO_ERROR`.

## Unknown future errors

Status categories should be stable and append-only at the public boundary.
Clients must treat unrecognized values as failures, retain the raw numeric
value where possible, and avoid assuming that output is valid. They should
show a generic message and preserve any diagnostic text without relying on
its exact wording. Adapters may map an unknown native value to a generic
runtime exception while retaining the raw code as structured context.

This proposal does not assign final numeric values, define a logging
service, or promise that every failure can produce a detailed diagnostic.
