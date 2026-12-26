# Interoperability ownership and memory contract

This proposal connects the engine's [resource lifetime rules](resource-lifetime-contract.md)
and [public C API](c-api-contract.md) to foreign runtimes. Every cross-boundary
resource has one owner, a documented borrow interval, and a matching release
operation. It does not promise zero-copy operation or specify runtime
finalizers.

## Ownership matrix

| Resource path | Owner | Borrow interval / mutability | Retention and release |
| --- | --- | --- | --- |
| Python or Node caller input -> C call | Calling runtime | Borrowed read-only or writable only for the synchronous call; caller must keep backing storage alive and stable | Native code does not free or retain it after return. For async operations, binding copies it or uses a runtime-supported pin/reference whose lifetime covers completion and cancellation. |
| C descriptor -> native operation | Native library owns a copied/validated descriptor | Input descriptor is borrowed only during create call | Native operation stores its own validated descriptor values, not the caller's descriptor pointer. |
| Native engine/operation handle -> binding wrapper | Native library owns; wrapper owns the opaque handle value | Wrapper may call while not closed; one wrapper owns one handle | Explicit `close()` / `dispose()` invokes the matching C destroy function once. Finalizers are fallback only and must not call into a shut-down library. |
| Native internal audio buffers and scratch | Native operation or processor | Private to the active call/operation | Released by native RAII with the allocator that created them. Never expose pointers as caller-owned allocations. |
| Native output -> caller | Caller-provided synchronous destination, or explicitly owned native result handle | Writable view borrowed during call; no use after return unless ownership is explicitly transferred | Prefer writing into caller storage where safe. Otherwise return a native result handle with a matching release function; bindings copy to runtime memory before releasing it if required. |
| Native diagnostic -> caller | Native operation/result until next state change or destruction | Borrowed text/fields valid only for documented result interval | Bindings copy into a language exception/value before the interval ends. Do not retain native diagnostic pointers. |
| Async completion/cancellation callback -> runtime | Binding owns registration; native operation may borrow callback only for its registered lifetime | Callback must be invoked only while runtime and operation are valid, on documented thread/queue | Cancellation prevents later callbacks; teardown waits for in-flight callback completion before releasing callback state. Exact API is deferred. |

No allocator crosses the C boundary as an implicit convention. Memory
allocated by the native library is released through its API, and runtime
memory is released by its own runtime. A pointer value copied into another
language does not transfer ownership or extend lifetime.

## Python borrowed input and cleanup trace

1. Python obtains a buffer-protocol view and inspects shape, scalar format,
   strides, mutability, and contiguity. It rejects unsupported layouts or
   prepares a conversion/copy before calling native code.
2. For a synchronous call, the binding holds a strong reference to the
   exporting Python object and keeps the buffer view acquired for the full
   native call. The GIL may be released around processing only while those
   references remain held and the native contract guarantees it will not
   call Python.
3. Native code borrows the pointer only until the call returns and does not
   retain it. The binding releases the buffer view and references after
   native completion, including an error path.
4. If future processing is asynchronous, the binding must copy into
   operation-owned memory or maintain an explicit strong reference/pin
   until completion or cancellation has fully joined. It must not rely on
   the caller keeping a local variable alive.

The CLI and TUI should call shared Python operations above this adapter;
they should not construct C descriptors or hold native pointers themselves.

## Node.js result lifetime and cancellation trace

1. JavaScript passes a `TypedArray` or `Buffer`. The Node binding validates
   the view's `byteOffset`, `byteLength`, element type, shape, and strides;
   the underlying `ArrayBuffer` may contain unrelated bytes before or after
   the view.
2. For synchronous work, the addon holds a strong reference to the
   JavaScript object and passes only the view's start pointer and validated
   extent. It never assumes that the backing store begins at offset zero.
3. For asynchronous work, an operation object retains a reference to the
   `ArrayBuffer` (or copies the view) until the worker has stopped using it.
   Cancellation is requested on the operation; the promise rejects or
   resolves only after native work has stopped and no callback can access
   the buffer.
4. If native code returns an owned result handle, the binding copies data
   into a new JavaScript-owned `Buffer`/`TypedArray`, then calls the matching
   native release function in a `finally` path. The returned JS object owns
   its bytes independently and remains valid after the operation closes.
5. Listener and operation references are removed after completion/cancel;
   native teardown waits for any already-running completion callback before
   releasing callback state. No callback may target a destroyed JS object
   or a closing environment.

## Failure and early disposal

If native construction fails, no usable handle is returned. If a wrapper
has acquired a handle before a later binding step fails, the wrapper closes
it in `finally`/scope cleanup. Closing an operation requests cancellation
when active, waits for work and callbacks to stop, releases native children,
then invalidates the wrapper. Repeated close is idempotent at the wrapper
level; use of a closed wrapper raises a language-level state error.

Each language exception or rejection is created from a copied status and
diagnostic. It does not retain native pointers. Invalid buffer dimensions,
out-of-range views, unsupported representations, and invalid handles are
rejected before native pointer use wherever possible.

## Required tests

- Dispose an engine/operation early and verify exactly-once native release;
  verify repeated wrapper close is safe.
- Force failure after each native construction step and verify previously
  acquired resources are released, with no handle exposed.
- Pass Python non-contiguous, read-only, and sliced buffers; verify accepted
  strides are honored or unsupported layouts are rejected before access.
- Pass Node `TypedArray` and `Buffer` views with nonzero byte offsets and
  small byte lengths; verify access remains inside the view bounds.
- Drop the caller's last ordinary reference during an async operation and
  verify the binding's retained reference or copy remains valid until
  completion/cancellation.
- Cancel while work is active and verify no callback occurs after
  cancellation completion or environment shutdown.
- Attempt invalid access after close and verify a deterministic language
  error, not a native dereference.
- Exercise destruction from the documented thread and reject or safely
  marshal cleanup from an unsupported thread. Run address/thread sanitizers
  on native ownership paths where available.

This contract deliberately leaves exact callback APIs, finalizer mechanics,
zero-copy guarantees, and concrete C release functions to later API and
binding implementation reviews.
