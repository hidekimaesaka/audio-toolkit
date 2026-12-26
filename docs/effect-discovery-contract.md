# Effect registration and discovery contract

This proposal defines how the engine makes built-in processors discoverable
and how a caller selects one for creation. It builds on the
[processor contract](processor-contract.md) and keeps registry behavior
deterministic. It does not define a plugin ABI or load executable code from
external files.

## Registry model

Use an explicit registry owned by the engine instance and populated during
engine construction from trusted, built-in effect descriptors. Registration
finishes before the engine is made available to callers. Once published,
the registry is immutable: concurrent lookups can read it without racing
with registration, and listing order is deterministic.

This is preferred to implicit static self-registration. Static registration
can depend on linker dead-stripping and initialization order across
translation units, making available effects differ between builds. Explicit
registration makes the set of included effects auditable and gives
initialization failures a clear construction path. If registration fails,
engine construction fails and cleans up already-created registry state; no
partially populated engine is published.

## Identifier and descriptor

Each effect has a stable, case-sensitive identifier within the public
registry namespace. Identifiers use a restricted ASCII form such as
`gain` or `delay`; whitespace, control characters, path separators, and
locale-dependent case folding are not allowed. Human-readable names and
descriptions may change without changing identity and are never used as
lookup keys.

A descriptor includes:

- identifier, display name, and optional description;
- processor capability information defined in
  [`processor-contract.md`](processor-contract.md): supported formats,
  channel constraints, block limits, frame-count behavior, aliasing,
  statefulness, tail/drain, reset, and thread-safety properties;
- parameter descriptors: identifier, display name, type, units, valid range
  or choices, default, and update timing;
- a descriptor/schema version for clients to detect incompatible metadata
  changes, without implying a stable C++ ABI.

Descriptors are data. Listing or querying them must not execute effect code,
open files, allocate effect-specific runtime resources, access the
filesystem, or load libraries. Creation occurs only after the caller
explicitly selects a registered identifier and supplies validated
parameters.

Example descriptor (illustrative):

```text
identifier: "gain"
display_name: "Linear gain"
capabilities:
  input: [float32]
  channels: 1..8
  frame_behavior: same_as_input
  in_place: exact_same_range
  stateful: false
  drain_tail: false
parameters:
  - id: "linear_gain"
    type: float
    units: "linear multiplier"
    range: [0.0, 4.0]
    default: 1.0
    update: block_boundary
```

Actual formats, ranges, and descriptor fields must match the implementation
and the processor contract; this example does not commit to a built-in gain
effect or its final limits.

## Discovery-to-creation sequence

1. The caller creates an engine. Its built-in registry is fully populated
   before creation succeeds.
2. The caller lists descriptors or queries a known identifier. Results are
   returned in deterministic identifier order and describe capabilities
   without constructing processors.
3. The caller selects an exact identifier and supplies parameters.
4. The engine checks that the identifier exists, validates parameters
   against the descriptor, and creates a private processor instance.
5. The pipeline prepares the instance for its actual format and block
   capacity. Preparation can still fail if runtime constraints are not met;
   discovery is not a guarantee that every configuration is valid.
6. The caller receives a usable operation only after all requested stages
   prepare successfully. Ownership and teardown follow the processor and
   resource lifetime contracts.

## Conflicts and unavailable effects

Duplicate identifiers are a registration error. Engine construction fails
with a conflict diagnostic identifying the duplicate; the implementation
must not silently choose whichever registration ran first or overwrite an
existing entry. Duplicate parameter identifiers within one descriptor are
also invalid.

An unknown identifier returns an `UNKNOWN_EFFECT`/not-found category and
does not create a partial processor. A known effect whose requested
parameters or format are unsupported returns the corresponding
invalid-argument or unsupported-format status. These are distinct from an
effect that was not compiled into the engine; to callers, an absent built-in
is unavailable by identifier, with no filesystem search or automatic
download attempt.

Clients may cache descriptor data for display, but must validate creation
against the live engine because descriptor versions and available built-ins
can vary by build. A descriptor change that narrows capabilities or changes
parameter meaning requires a schema/version change. Adding a new effect is
compatible for clients that ignore unknown identifiers; removing or
redefining an existing identifier is not a silent compatible change.

## Concurrency and security boundary

The immutable registry supports concurrent reads after engine construction.
Processor creation may allocate and is not required to be real-time safe.
The thread-safety of created instances is described by each processor's
capabilities; the registry itself does not make instances thread-safe.

No dynamic plugin loading, filesystem scanning, environment-driven module
loading, or execution of registry-provided code is part of this design.
Identifiers select only code already compiled into the trusted engine.
This avoids turning audio file metadata or user-controlled paths into code
loading instructions. If external plugins are proposed later, they require
a separate threat model, trust/signature policy, isolation model, versioned
ABI, and explicit user consent before implementation.

Public C descriptor representation, enumeration handle lifetime, numeric
status values, and compatibility policy remain for issue #15. This proposal
does not define a public C++ ABI or package-level plugin mechanism.
