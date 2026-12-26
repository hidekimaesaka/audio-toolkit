# Node.js binding architecture

This proposal maps JavaScript and TypeScript calls to the public C API using
a Node-API addon. It follows the [C API contract](c-api-contract.md),
[interoperability ownership rules](interoperability-ownership.md), and
[buffer contract](audio-buffer-contract.md). It is a design only: no addon,
dependency, package name, or npm release is selected here.

## Package boundary

Keep a small TypeScript/JavaScript layer over a native addon:

```text
TypeScript public API and value conversion
                   |
        Node-API addon boundary
                   |
         public C API only
                   |
          native engine library
```

The addon may use C++ internally but must call only the public C API and
must not expose private engine classes. Node-API provides a compatibility
boundary for addon binaries across supported Node versions when used
correctly; it does not make this project's C ABI stable and does not remove
the need to test OS, architecture, compiler runtime, and library packaging.

The package should provide TypeScript declarations alongside its JavaScript
entry point. Exact directory and package names remain provisional. Keep raw
native handles private behind wrapper objects with explicit `close()` and
well-defined error conversion.

## TypeScript usage sketch

```typescript
import { AudioEngine } from "audio-toolkit";

const engine = new AudioEngine();
try {
  const info = await engine.inspect("input.wav");
  await engine.process("input.wav", "output.wav", { effect: "gain" });
} catch (error) {
  if (error instanceof UnsupportedFormatError) {
    console.error(error.status, error.message);
  } else {
    throw error;
  }
} finally {
  await engine.close();
}
```

Names and async behavior are conceptual. Exceptions carry stable status
categories and copied diagnostics; consumers branch on categories, never
message text. A future synchronous API may be appropriate for small bounded
operations, but long file processing should not block the JavaScript event
loop.

## Synchronous and asynchronous operations

Synchronous calls are simple and have a clear borrow interval, but can
monopolize the event loop for decode, processing, or I/O. Restrict them to
operations proven short and bounded. Asynchronous work should use a Node-API
async worker or equivalent supported mechanism: validate inputs on the JS
thread, retain required backing stores, execute native work without JS API
calls on the worker thread, then settle the promise on the JS thread.

The worker must not call JavaScript from a native processing thread. Progress
callbacks require a separate thread-safe queue/dispatch design and are not
assumed by this proposal. Cancellation signals the native operation and
completes only after the worker has stopped accessing buffers and released
operation resources.

## TypedArray and Buffer views

For each `TypedArray`/`Buffer`, validate element type, `byteOffset`,
`byteLength`, logical shape, and any stride metadata before forming a native
view. The pointer is the backing-store base plus the view's byte offset;
never assume the view begins at offset zero. Check all size arithmetic for
overflow and ensure the declared frame/channel extent fits within the view.

Node buffers generally expose contiguous bytes; arbitrary planar or
non-contiguous layouts need an explicit supported descriptor or a copy.
Reject unsupported views rather than flattening them without preserving
channel and frame semantics. Respect read-only/immutable contracts and do
not let native code write into a view unless the API requires a writable
destination and the backing store permits it.

For synchronous calls, hold a strong reference to the JavaScript object for
the full native call. For asynchronous work, retain a reference to the
backing `ArrayBuffer`/view through completion or cancellation, or copy the
view into native-owned memory before queueing. Worker completion must not
release the reference while native code can still read or write it.

## Cancellation and worker teardown

An operation wrapper tracks created, running, cancellation-requested,
completed, failed, and closed states. `cancel()` requests cancellation but
does not immediately free buffers or destroy a native handle in use. The
promise settles after the worker reaches a safe point, stops all access,
performs native cleanup, and prevents any later callback. `close()` waits
for this teardown or returns a promise representing it. Calls after close
reject with a deterministic state error.

Environment shutdown must stop or join workers and suppress JS callbacks
before releasing callback references. A finalizer must not block the event
loop or access a destroyed Node environment; explicit asynchronous close is
the deterministic path. Exact worker teardown and finalizer behavior need
implementation-specific Node-API review.

## Errors and result ownership

Map C status categories into JavaScript error subclasses with `status` and
optional copied diagnostic fields. Unknown future statuses become a generic
native error and retain the raw code. End-of-stream is a normal completion
condition, not an I/O exception.

Prefer returning JavaScript-owned output buffers. If native code returns an
owned result handle, copy its data into a new JS `Buffer`/`TypedArray` and
release the native result in a `finally` path. Do not attach a native pointer
to a JS object without a defined owner and release mechanism. Input backing
stores are borrowed only for the documented synchronous call or retained
worker lifetime.

## Compatibility and native artifacts

Node-API version support is distinct from the engine C ABI. Document and
test a matrix of Node.js versions/N-API levels, OS, architecture, compiler
runtime, and packaged native library. Prefer a small number of supported
prebuilt artifacts only after packaging constraints are verified. Source
builds may require a supported compiler and the pinned native dependencies;
install scripts must not download unpinned executable code.

Package the addon and its native dependencies in controlled package paths.
On each platform verify loader search behavior, architecture matching,
linkage/runtime requirements, and licensing notices. The package must fail
with a useful error if its native library is unavailable; it must not load
an arbitrary same-named library from the working directory.

## Test strategy

- Test TypeScript declarations against representative success, failure, and
  async signatures.
- Test `Buffer` and typed-array views with nonzero offsets, truncated byte
  lengths, wrong element types, and overflow-sized dimensions.
- Test cancellation before start, during work, after completion, and while
  a worker is shutting down; assert no access or callback occurs afterward.
- Measure event-loop responsiveness during a representative long-running
  operation and verify native work does not run synchronously on the JS
  thread.
- Test early wrapper disposal, repeated close, failed handle construction,
  unknown status conversion, and copied result lifetime.
- Verify native artifact loading and error behavior in clean installations
  for every supported platform/runtime combination.

This proposal does not commit to browsers, dynamic plugin loading, npm
publishing, or a specific wrapper dependency.
