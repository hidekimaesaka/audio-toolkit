# Resource ownership and lifetime contract

This proposal defines internal ownership rules for the engine before
concrete buffer or handle types are selected. It aims to make cleanup
deterministic across normal completion, initialization failure, and
cancellation. It does not define language-runtime garbage collection or
promise zero-copy behavior.

## General rules

1. Every resource has one clear owner responsible for releasing it. Ownership
   may move, but two owners must never both believe they must release the
   same resource.
2. Prefer engine-owned RAII resources for objects whose lifetime spans an
   operation: sources, sinks, processors, and scratch allocations. Their
   destructors release resources acquired by the corresponding object.
3. A borrowed view does not own or extend the lifetime of its storage. It is
   valid only for the documented call or operation interval and must not
   outlive the owner.
4. Do not retain a pointer, reference, span, or callback into caller-owned
   memory after the call returns unless the API explicitly transfers or
   retains ownership under a separately specified contract. No such
   retention is assumed here.
5. A move transfers ownership and leaves the source empty and safe to
   destroy. Copying an owning handle is prohibited unless the copy is
   explicitly defined as an independent resource or a reference-counted
   reference with specified shutdown semantics.
6. Release a resource with the same allocator and release operation that
   acquired it. Cross-library allocations must be freed by their originating
   library or adapter. No custom allocator is selected by this proposal.
7. Cleanup must be safe during stack unwinding and must not throw. A failure
   while releasing one resource must not skip cleanup of other resources;
   where a release can fail, report it through the operation's diagnostic
   path without throwing from a destructor.

## Lifetime table

| Resource | Owner | Borrowed access and lifetime | Release / invalidation |
| --- | --- | --- | --- |
| Engine instance | The creator that receives the owning engine handle | Calls may borrow the engine only while the handle is valid. Concurrent calls require an explicit thread-safety contract; none is implied. | Destroy the handle after all operations and child resources have stopped. Destruction invalidates all borrowed engine references. |
| Processing operation | Engine or caller, depending on the eventual API; exactly one must own it | The coordinator borrows its source, processors, and buffers while the operation is active. | Completion, cancellation, or failure closes the operation and releases its children in reverse acquisition order. A completed/cancelled handle cannot be reused unless reset is explicitly supported. |
| Source and output sink | The operation that creates them | Decoder/encoder state is private to its adapter. The coordinator may call it only while the operation is active. | Close on normal completion, cancellation, or failed setup. Then destroy the adapter. Do not expose library handles to callers or processors. |
| Processor instance | The processing operation or pipeline that creates it | The pipeline may borrow it for prepare/process/drain calls. A processor may not retain a block view beyond a call unless a later processor contract expressly permits it. | Destroy after drain or abort and before releasing resources it depends on. A reset does not transfer ownership. |
| Owned audio buffer | The component that allocates or receives ownership through an explicit transfer | Views may be borrowed for one processing call or a documented operation interval. | Release with the allocator that created it. Moving the buffer transfers ownership and invalidates views into the old owner. |
| Caller-provided buffer | The caller | The engine borrows it only for the documented call. The caller must keep it alive and stable for that duration and must not concurrently mutate it unless permitted. | The engine never frees it. All engine references expire when the call returns. Retaining it asynchronously requires a separate retain/copy API and is not assumed. |
| Buffer view / slice | No owner; it is a non-owning reference | Valid only while the underlying owner remains alive and the referenced region remains unchanged. Bounds and mutability follow the buffer contract. | Invalid as soon as the owner releases, reallocates, moves, or otherwise invalidates its storage. Never free a view. |
| Scratch memory | The processor or operation that allocates it | Private to the allocating component and its active call unless explicitly operation-scoped. It is not returned as durable output. | Release at the end of its call or operation. It must not alias caller storage unless the buffer contract explicitly allows it. |
| Diagnostic data | The component that creates it, then the API result/diagnostic owner specified by the C contract | Borrowed diagnostic text or structured detail is valid only for the documented result lifetime. | Copy into caller-owned storage or release through the matching API before its owner expires. Exact ABI lifetime remains for issue #15. |

The eventual C and language APIs must make the owner and release operation
visible. A wrapper finalizer may be a fallback, but deterministic explicit
close/release is required for resources that hold files, native state, or
large buffers. Runtime-specific finalizer behavior is deferred to binding
issues #17 and #18.

## Normal teardown

For a successful file-processing operation:

1. The caller requests cancellation or the source reaches end-of-stream.
   The coordinator stops requesting new input.
2. On normal end-of-stream, stateful processors drain their documented
   output tails. On cancellation, the pipeline aborts and does not promise
   to emit a complete tail unless a processor contract says otherwise.
3. The coordinator finishes accepted output or records a failure if the
   sink cannot finish. The operation marks itself terminal so no new process
   call can use its buffers or processor state.
4. The operation closes the sink and source, destroys processors, and
   releases operation-owned buffers and scratch storage. Cleanup follows
   reverse acquisition order so dependent resources are destroyed before
   the resources they depend on.
5. The caller releases the operation handle, then the engine handle after
   all operations are gone. Borrowed views become invalid at the end of
   their documented interval, not at some later garbage-collection event.

If a result buffer is transferred to the caller, it is removed from the
operation's ownership before teardown. The caller then releases it with the
matching API. Until a transfer contract exists, implementations should
prefer copying results into caller-provided storage or returning a clearly
owned result handle rather than exposing an ambiguous pointer.

## Failed construction and partial initialization

Construct resources in dependency order and keep each newly acquired
resource under an RAII owner immediately. If opening a source succeeds but
creating the sink or preparing a processor fails, unwind every successfully
created resource in reverse order. Do not publish a usable operation handle
until all required initialization has succeeded. Do not leave an output
file handle open or retain caller pointers after returning the error.

For example, if source creation succeeds, sink creation succeeds, and
processor preparation fails, the operation closes the sink, closes the
source, destroys processor state that was partially created, and returns a
failure. The error contract (#13) determines the status and diagnostic; the
output policy must state whether an empty or partial destination is removed,
retained, or marked incomplete. This proposal does not choose that policy.

Each resource is released exactly once. A failed release must be recorded
without skipping remaining cleanup. Constructors or factory functions
should either return a fully constructed owner or fail while their local
RAII state cleans up; callers must not be responsible for manually
repairing partially initialized objects.

## Cancellation and concurrent access

Cancellation is a request to the operation coordinator, not permission to
destroy resources from another thread while processing is using them. The
coordinator observes cancellation at defined safe points, stops new input,
and performs orderly teardown. The caller must wait for cancellation or
completion before releasing storage borrowed by an active call.

Until a processor or handle explicitly declares otherwise, calls on one
operation are serialized. Separate operations may run concurrently only
when they do not share mutable buffers, processor instances, or non-thread-
safe library state. This proposal establishes no real-time callback
guarantees: allocation, blocking I/O, destruction, and cancellation waits
must stay out of any future real-time callback unless a dedicated contract
proves them safe. Thread-affinity and asynchronous callback rules remain
open for pipeline and binding proposals.

## Caller-provided versus engine-managed storage

| Choice | Advantages | Costs / risks |
| --- | --- | --- |
| Caller-provided storage | Gives the caller control of allocation and can avoid a result copy. Lifetime and capacity remain visible to the caller. | The caller must keep storage valid and unmodified for each borrow, supply valid dimensions, and not assume the engine can retain it after return. Cross-runtime pointer validity needs binding-specific rules. |
| Engine-managed storage | Keeps internal working memory and decoder state private; RAII can provide deterministic cleanup on every exit path. | Requires a visible ownership-transfer or release API for results and can add allocation or copies. Allocator pairing must be maintained across library boundaries. |

Use engine-managed storage for internal state and scratch data. Permit
caller-provided buffers only as synchronous borrows with explicit size,
mutability, and lifetime rules. Decide whether output can be caller-provided,
returned as an owned handle, or both in issue #8 and the C API issue #15.
Do not promise zero-copy across language boundaries; a binding may need to
copy or retain the backing storage to satisfy its runtime's lifetime rules.

## Unsafe patterns and review checks

- **Returning a view into a local or temporary buffer:** the view dangles
  when the owner is destroyed. Review that every returned view has a live,
  documented owner and that tests access it only within that lifetime.
- **Keeping a caller pointer for asynchronous work after the call returns:**
  the caller may release or move its storage. Review every stored pointer,
  span, callback, and deferred task for an explicit retain/copy and
  cancellation path.
- **Freeing memory with a different allocator or library:** this can corrupt
  memory or leak it. Trace each allocation to the matching release function,
  including miniaudio and future runtime APIs.
- **Destroying a processor or buffer while another thread is using it:**
  this creates a use-after-free or data race. Verify synchronization and
  that cancellation joins/stops work before teardown.
- **Copying a raw owning handle:** two apparent owners can double-release
  the resource. Make owners move-only or define and test reference-counted
  semantics explicitly.
- **Partial initialization without rollback:** an early return can leak a
  file handle or scratch allocation. Review each failure edge and add tests
  that force failures after each acquisition point.
- **Using a view after resize, move, or owner destruction:** its pointer or
  range may no longer refer to valid storage. Test invalidation boundaries
  and ensure APIs do not expose views beyond them.

Use leak detection and address/thread sanitizers where supported to help
find leaks, double frees, use-after-free, and data races. Sanitizers do not
replace an ownership review: tests should also cover early disposal,
construction failure at each step, cancellation during work, and access
after a handle becomes terminal.

## Decisions left open

Concrete buffer layout and view invalidation rules belong to issue #8.
Error and diagnostic behavior belongs to #13; thread-safe processor
operations and drain semantics belong to #10 and #11; public ownership and
release declarations belong to #15. This proposal does not select a custom
allocator, implement pools, define finalizers, or guarantee that any
operation is safe inside a real-time callback.
