# C++20 coding conventions

These conventions apply to native C++ source and headers in Audio Toolkit.
They are intentionally small enough to use in patch review. They describe
current review guidance, not decisions that belong to the still-evolving
buffer, error, and public C API contracts.

## Naming and namespaces

- Use `snake_case` for functions, variables, and data members; use
  `PascalCase` for types. Use descriptive names that identify units where
  ambiguity is possible, such as `sample_rate_hz` and `frame_count`.
- Keep implementation names in the `audio_toolkit` namespace and use nested
  namespaces only for meaningful components. Do not add broad `using`
  directives to headers.
- Use `SCREAMING_SNAKE_CASE` only for macros required by platform or C
  interfaces. Prefer `constexpr` values and typed functions in C++ code.
- Public C names and exported declarations follow the separate C API
  proposal; do not expose C++ names or types through that boundary.

## Includes and headers

- A header includes what it directly uses and must compile when included on
  its own. Use forward declarations only when they safely reduce coupling.
- Public C headers belong under `include/audio_toolkit/` and include only
  C-compatible declarations. Keep private C++ headers under `src/` and out
  of the installed include path.
- Prefer project headers before standard-library headers, then third-party
  headers, with a blank line between groups. Do not rely on transitive
  includes.
- Avoid cyclic includes. Put shared declarations in the narrowest owning
  header rather than introducing a catch-all header.

## Formatting and declarations

Use four spaces for indentation, no tabs, and the repository's `.editorconfig`
line-ending and final-newline settings. Keep one statement per line. Put
opening braces on the same line for functions and control statements. Break
long parameter lists one parameter per line with a trailing comma where the
syntax permits it.

Example declaration:

```cpp
[[nodiscard]] Result process_block(
    const AudioBufferView& input,
    AudioBufferView output,
    std::size_t frame_count);
```

The exact `Result` and buffer types are illustrative and depend on their
respective contracts. Mark a return `[[nodiscard]]` when ignoring it would
discard an error, status, or meaningful result. Use `const` for inputs and
members that are not modified. Pass small trivial values by value and larger
read-only objects by `const` reference or view; make ownership transfer
explicit in the type and operation.

## Resource management and errors

- Use RAII and standard-library ownership types for C++ resources. Prefer
  values and `std::unique_ptr` for unique ownership; avoid owning raw
  pointers and manual `new`/`delete`.
- Make borrowed data visibly non-owning and keep its lifetime within the
  documented owner. Do not store caller-provided views beyond a call unless
  an explicit retention contract exists.
- Do not throw across a C API entry point. Translate exceptions at the
  boundary according to the error contract. Internal exception-versus-result
  choices remain open where issue #13 does not prescribe them.
- Error paths must release already-acquired resources and must not silently
  substitute invalid audio metadata or formats.
- Do not add global warning flags or compiler options. Apply target-specific
  options only after the target and supported compiler behavior are agreed.

## Review example

Avoid a mutable, unowned pointer and an ambiguous integer result:

```cpp
int process(float* samples, int count);
```

Prefer types and names that expose the intent and extent; the exact result
and buffer APIs remain subject to their contracts:

```cpp
[[nodiscard]] ProcessResult process(
    AudioBufferView input,
    AudioBufferView output,
    std::size_t frame_count);
```

Review that the views remain valid for the call, the output is writable,
the frame count fits both buffers, and any failure is checked by the caller.
The improved declaration alone does not prove those runtime conditions.

## Checking changes and exceptions

There is no formatter or formatting CI job yet. Review patches against these
conventions and run `git diff --check` for whitespace errors. Do not add a
formatter dependency or reformat unrelated files as part of a feature. If a
local convention conflicts with an established API, compiler requirement,
or adjacent code, keep the exception narrow and explain it in the review or
code comment where the reason will matter to a future maintainer. Propose a
change to this guide when the exception reveals a reusable rule.

## Decisions still open

Exact error-result types, buffer/view types, thread safety, processor
lifecycle, and public C declarations remain in issues #8, #10, #11, #13,
#14, and #15. Follow their accepted contracts rather than inventing
competing policies in implementation code.
