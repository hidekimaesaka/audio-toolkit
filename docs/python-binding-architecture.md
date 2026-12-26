# Python binding architecture

This proposal maps the shared C API to a Python package through a thin
pybind11 extension. It follows the [C API contract](c-api-contract.md),
[interoperability ownership rules](interoperability-ownership.md), and
[buffer contract](audio-buffer-contract.md). It is conceptual: no binding
code, package name, or release workflow is committed here.

## Package boundary and imports

Keep Python-facing operations above the native adapter:

```text
Python application operations (shared by CLI and TUI)
                    |
       public Python package API
                    |
       pybind11 extension module
                    |
       public C API only
                    |
          native engine library
```

The extension may be compiled as C++ to use pybind11, but it calls only
public C functions and opaque handles. It must not include private engine
headers or expose private C++ types in Python objects. Python modules should
own argument normalization, user-facing exceptions, and value conversion;
CLI/TUI output formatting remains in those applications. Both interfaces
consume shared Python operations rather than reaching into the extension
independently.

The eventual import layout may resemble:

```text
audio_toolkit/
    __init__.py       # stable high-level imports
    _native.*         # pybind11 extension, private module
    operations.py     # reusable inspect/process operations for CLI and TUI
    errors.py         # Python exception classes and status conversion
```

Names are provisional. Keep `_native` private so the package can evolve
without making low-level handles the primary user API.

## Usage sketches

Success with deterministic cleanup:

```python
from audio_toolkit import AudioEngine

with AudioEngine() as engine:
    info = engine.inspect("input.wav")
    result = engine.process("input.wav", "output.wav", effect="gain")
```

The context manager owns and closes the native engine/operation resources.
If returned metadata is a Python value, it owns copied scalar/string data
and remains valid after the context closes.

Invalid input:

```python
try:
    engine.process("input.wav", "output.wav", sample_rate_hz=0)
except InvalidArgumentError as error:
    print(error.status, error)
```

Native status categories become documented Python exception subclasses.
Exception attributes preserve the stable category and optional copied
diagnostic; callers should not parse message text. Unknown future statuses
map to a generic `AudioToolkitError` with the raw numeric status retained.

## Inputs, buffers, and lifetime

Paths and scalar arguments are validated in Python for ergonomic messages
and validated again by the C API for safety. File identity is not treated
as proof of format or trusted access. The decoder remains responsible for
source parsing.

For buffer-protocol inputs, inspect scalar format, shape, strides,
read-only status, and byte extent before passing a pointer. Hold a strong
reference to the exporter and keep its `Py_buffer` acquired through the
entire synchronous C call. Native code borrows input only for that call and
must not retain it. For non-contiguous data, either pass a supported stride
descriptor or make an explicit contiguous copy; do not silently flatten or
reinterpret unsupported strides. Output must be writable and large enough
for its declared capacity.

The first binding should prefer synchronous operations. If a future
operation is asynchronous, it must copy into native-owned storage or hold a
strong reference/pin until completion and cancellation have fully stopped
native access. Releasing the GIL is safe only around work that cannot call
Python and while the exporter reference and buffer view remain held. Do not
invoke Python callbacks from worker threads without an explicit GIL and
shutdown design.

Native result handles are released through the matching C API, never Python
`free()`. Copy result data into Python-owned objects before releasing a
native result. A finalizer may be a fallback, but context-manager close and
explicit `close()` provide deterministic release. Close is idempotent;
methods on a closed object raise a Python state error.

## Errors and resource cleanup

Every extension entry point catches C++ exceptions and translates C status
values. No exception crosses the C API. If wrapper allocation or conversion
fails after creating a native handle, release the handle in scope cleanup.
When creation fails, do not expose a partially initialized Python object.
Diagnostics are copied before their C lifetime ends.

Suggested initial mapping:

| Native category | Python surface |
| --- | --- |
| Invalid argument | `InvalidArgumentError` (`ValueError`-compatible where appropriate) |
| Unsupported format | `UnsupportedFormatError` |
| Resource exhausted | `ResourceError` or `MemoryError` when the cause is allocation |
| I/O error | `AudioIOError` (`OSError`-compatible details where available) |
| Cancelled | `OperationCancelled` |
| End of stream | Normal completion/iterator termination, not an error exception |
| Unknown/internal | `AudioToolkitError` with raw status and copied diagnostic |

The exact inheritance tree is a package design decision, but statuses must
remain inspectable and message text must not be the programmatic contract.

## Packaging and native library loading

Build the extension against a documented Python/pybind11 compatibility
matrix and the project C ABI. Wheels include the extension and any native
library that cannot be reliably provided by the platform; runtime loading
must resolve libraries from package-controlled paths and must not select
arbitrary files from the current working directory. Linux wheel policy,
macOS architecture/universal packaging, and Windows runtime requirements
need per-platform review before release. No wheel format or supported
version list is frozen here.

Keep pybind11 and test-only dependencies out of the public runtime API.
Avoid requiring NumPy initially: Python's buffer protocol is sufficient for
generic views. If optional NumPy helpers are later added, they must remain
optional and follow the same stride, mutability, and lifetime checks.

## Test strategy

- Test success, invalid arguments, unsupported representations, unknown
  statuses, and deterministic context-manager/explicit cleanup.
- Test contiguous, sliced, non-contiguous, and read-only buffer-protocol
  inputs. Verify correct stride handling or a documented rejection.
- Drop external object references while a synchronous call is active and
  verify the binding-held exporter remains valid through return.
- If asynchronous work is introduced, test cancellation, exporter retention,
  callback shutdown, and GIL/event-loop responsiveness.
- Exercise multiple independent engines concurrently and reject concurrent
  use of one handle unless the native contract explicitly allows it.
- Test import and native-library loading from an installed wheel in clean
  environments on every supported OS/architecture tuple.
- Compare native results and statuses with direct C API tests so wrapper
  conversions do not change semantics.

Exact module names, wheel matrix, finalizer mechanics, async API, and
NumPy-specific behavior remain open until packaging and implementation are
planned.
