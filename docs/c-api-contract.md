# Public C API and ABI contract

This proposal defines a small, C-compatible boundary over the private C++20
engine. It is a design sketch, not a published header or a promise of
cross-platform binary compatibility. Language adapters call this boundary;
they do not depend on private C++ classes.

## Surface and conventions

The public declarations live under `include/audio_toolkit/` and compile as
C and C++. They use fixed-width integer types for externally visible
numbers, opaque handles for engine-owned resources, explicit structure-size
fields for extensible input descriptors, and status returns for every
operation that can fail. No `std::` types, exceptions, templates, C++ class
layouts, compiler-specific enums, or allocator-owned C++ strings cross the
boundary.

Exported functions use C linkage and a project visibility macro. Calling
convention and symbol visibility are consistent for the target platform.
The exact macro and platform list remain implementation work. A C++ caller
may include the header through `extern "C"` guards, but only the C
declarations are ABI.

Illustrative declarations:

```c
typedef struct at_engine at_engine;
typedef struct at_operation at_operation;

typedef int32_t at_status;

typedef struct at_audio_format {
    uint32_t struct_size;
    uint32_t sample_rate_hz;
    uint32_t channel_count;
    uint32_t sample_format;
    uint32_t frame_count_known;
    uint64_t frame_count;
} at_audio_format;

at_status at_get_abi_version(uint32_t* major, uint32_t* minor);
at_status at_engine_create(at_engine** result);
void at_engine_destroy(at_engine* engine);
at_status at_operation_create(
    at_engine* engine,
    const at_audio_format* input_format,
    at_operation** result);
void at_operation_destroy(at_operation* operation);
```

Names and fields are illustrative only. The final descriptors must follow
the accepted format and buffer contracts, validate every field, and define
their alignment and width for each supported ABI. `frame_count_known`
distinguishes unknown streaming length from a known zero-frame buffer.

## Version and compatibility policy

Expose an ABI major/minor query before clients use optional or newer
functions. A client checks the major version and the minimum minor version
needed for the functions and descriptor fields it uses. A major mismatch
means the client must not proceed. A newer minor may be used only when the
client can safely ignore appended fields and unknown status values.

Compatibility is defined per operating system, architecture, compiler ABI
where relevant, calling convention, and linkage mode. C linkage alone does
not guarantee binary compatibility across these combinations. The project
must publish a supported compatibility matrix before claiming a stable ABI.

Within a major version, preserve existing exported symbol names, function
signatures, calling conventions, existing structure field offsets and
meanings, status meanings, and ownership rules. Add new functions and append
new optional fields only when older clients can pass the older
`struct_size` and the library can detect the available prefix without
reading past it. Do not reorder or repurpose existing fields. A change to a
field's meaning, ownership, units, or requiredness is incompatible even if
its C type remains unchanged. Removing symbols or changing layouts requires
a major ABI version change and an explicit compatibility decision.

Libraries reject a structure smaller than the required prefix. For larger
structures, the callee reads only fields within `struct_size` and ignores
unknown trailing bytes. Callers zero-initialize reserved fields. Exact
minimum sizes and version gating are defined when headers are authored.

## Handles and ownership

Engine and operation handles are opaque and have one owner. Create functions
set output handles to null before work and publish a non-null handle only
after full successful construction. Destroy accepts null as a no-op and
releases only handles created by the matching library. Copying a handle
value does not create a second owner. Concurrent access is unsupported
unless a function's contract explicitly permits it.

Input descriptors and buffers are borrowed for the synchronous duration of
the call unless a later function explicitly documents retention. The
library does not free caller memory. Any owned result or diagnostic must
have a matching release function using the same library that allocated it;
no generic `free()` pairing is implied. Exact result-buffer ownership is
deferred to implementation.

## Status and diagnostics

Every fallible function returns an `at_status`. Success is a single stable
zero value; errors use stable categories whose numeric values are append-only
within an ABI major version. The bridge catches all C++ exceptions and
returns a failure status; an exception never crosses C linkage.

The proposed categories include invalid argument, unsupported format,
resource exhausted, I/O error, cancelled, end of stream, internal error,
and unknown effect. End of stream is a normal terminal status and is not
interchangeable with I/O failure. Older clients treat unknown numeric
statuses as failures and preserve the raw value if possible.

Diagnostics are associated with an operation/result rather than implicit
thread-local global state. A future query may return a borrowed diagnostic
view valid until the next state-changing operation or handle destruction;
callers copy text they need longer. The final header must specify this
precisely. Error categories, partial-output rules, and safe fallback
behavior follow the [error contract](error-contract.md).

## Illustrative C usage

Success path:

```c
at_engine* engine = NULL;
at_operation* operation = NULL;
at_status status = at_engine_create(&engine);
if (status != 0) {
    report_status(status);
    return 1;
}

status = at_operation_create(engine, &input_format, &operation);
if (status != 0) {
    report_status(status);
    at_engine_destroy(engine);
    return 1;
}

/* Process using calls defined by a later API proposal. */

at_operation_destroy(operation);
at_engine_destroy(engine);
```

Failure path, including safe partial construction handling:

```c
at_engine* engine = NULL;
at_operation* operation = NULL;
at_status status = at_engine_create(&engine);
if (status == 0) {
    status = at_operation_create(engine, &input_format, &operation);
}

if (status != 0) {
    report_status(status);
    at_operation_destroy(operation); /* null is accepted */
    at_engine_destroy(engine);       /* null is accepted */
    return 1;
}
```

The helpers and format variable above are illustrative application code.
Each API function must document which output parameters are initialized on
failure; the recommended rule is to null handles and zero scalar outputs
before returning.

## Verification and ABI evolution tests

For each supported platform/toolchain tuple:

1. Compile a minimal C source including only the public header and calling
   the version query. Compile a C++ source using the same header and link
   them against the library.
2. Build the library and run symbol-visibility/export checks so private C++
   symbols are not required by consumers.
3. Keep a small client built against the oldest supported header, link it
   against the new library, and verify version checks, structure-size
   prefixes, existing calls, statuses, and handle cleanup.
4. Where the matrix allows, run a new-header client against the previous
   compatible library and verify it detects missing minor-version features
   instead of calling them.
5. Compare exported symbols and descriptor layouts for each ABI tuple; a
   passing compile alone does not prove binary compatibility.

The versioned ABI unit is one documented OS/architecture/compiler-ABI/
calling-convention/linkage tuple. Cross-architecture compatibility is not
implied. This proposal does not freeze an ABI, publish headers, define DSP
functions, or guarantee compatibility across all platforms.
