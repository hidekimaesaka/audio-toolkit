# Audio buffer contract

This proposal defines how decoded samples are described in owned buffers and
borrowed views. It builds on the format fields in
[`audio-format-contract.md`](audio-format-contract.md) and the ownership
rules in [`resource-lifetime-contract.md`](resource-lifetime-contract.md).
It is a logical contract, not a concrete C++ or C struct.

## Logical descriptor

A buffer descriptor identifies:

- a scalar representation and channel count;
- a non-negative frame count and a frame capacity;
- the address of each channel's first scalar;
- a stride for stepping between frames within a channel;
- whether the view is readable, writable, or both;
- whether the storage is owned or borrowed and how long a borrow remains
  valid.

The descriptor also carries the sample rate and optional channel map from
the format contract when processing requires them. A view has no ownership
of its own. The owner must keep its storage alive and stable for the entire
documented view lifetime.

## Layout and offset examples

Stride is measured in scalar elements, not bytes. Let `base` be the address
of the first scalar, `s` the scalar width in bytes, `f` a frame index, and
`c` a channel index.

For two-channel interleaved data, the scalar offset is `f * 2 + c`; byte
offset is `(f * 2 + c) * s`. The frame stride for each channel is 2
scalars. For planar data, each channel has a base address, and the scalar
offset within that channel is `f * stride[c]`; a tightly packed plane has
stride 1 scalar.

Example: three frames of stereo 32-bit float data, with interleaved values
`L0, R0, L1, R1, L2, R2`:

| Frame | Left scalar offset | Right scalar offset | Interleaved byte offsets |
| --- | ---: | ---: | ---: |
| 0 | 0 | 1 | 0, 4 |
| 1 | 2 | 3 | 8, 12 |
| 2 | 4 | 5 | 16, 20 |

The buffer contains `3 frames * 2 channels = 6` scalar values and
`6 * 4 bytes = 24 bytes` of sample storage. The left plane in a tightly
packed planar buffer has offsets 0, 1, 2 scalars; the right plane has
offsets 0, 1, 2 relative to its own base. If the two planes are adjacent,
their combined sample storage is also 24 bytes. Padding between rows or
planes is allowed only when represented by explicit strides or plane
addresses; it is not included in the minimum sample-byte count.

## Size, capacity, and validity

- `frame_count` is the number of initialized, readable frames in the view.
  It can be zero.
- `capacity_frames` is the number of frames that fit in the owned region
  under the descriptor's strides. It must be at least `frame_count`.
- A read-only input requires initialized storage for every frame in
  `[0, frame_count)`. A writable output must have capacity for every frame
  the operation may write; its resulting frame count is reported
  separately.
- Channel count must be positive for audio samples. A zero-frame buffer
  with a valid format is valid and must not require dereferencing its data
  pointer. A null pointer is allowed only when no sample can be accessed.
- Strides must be positive for non-empty data and large enough that
  different logical frames in a channel address valid scalar locations.
  Any negative-stride or reversed view needs a separately defined contract
  and is not supported by this proposal.
- Every multiplication and addition used to calculate scalar offsets,
  byte offsets, plane extents, or allocation sizes must be checked for
  integer overflow before pointer arithmetic or allocation.
- The address range implied by each plane, stride, frame count, and scalar
  width must fit within the backing storage. The owner provides enough
  storage; the engine validates all dimensions and arithmetic it can
  observe but cannot prove arbitrary caller pointer provenance.
- Alignment must satisfy the scalar type's alignment. SIMD-specific
  alignment is not required by this base contract; optimized processors
  must either handle unaligned input or explicitly request and validate a
  stronger alignment.

Scalar representation and sample rate follow the format contract. A
consumer must reject unsupported scalar types instead of reinterpreting
their bytes. For an empty buffer, frame count and capacity may both be
zero; channel and scalar format metadata remain valid so the buffer's
meaning is unambiguous.

## Views, slices, and invalidation

A slice `[first_frame, first_frame + count)` is valid only when
`first_frame <= frame_count` and `count <= frame_count - first_frame`.
Use subtraction-based bounds checks to avoid overflow in
`first_frame + count`. A zero-length slice at exactly `frame_count` is
valid and does not dereference storage.

Every view and slice is invalidated when its owner is released, moved,
reallocated, resized in a way that relocates storage, or otherwise changes
the referenced range. A view must not survive the synchronous call for
which it was borrowed unless an operation-level lifetime is expressly
specified. Changing sample values does not invalidate a view, but concurrent
mutation while a processor reads those values is forbidden unless a
separate synchronization contract allows it.

An invalid slice, a view whose computed extent exceeds backing storage, or
a view used after invalidation is a caller contract violation. At an API
boundary, detectable invalid dimensions or bounds return an invalid-argument
status. The engine cannot reliably detect a dangling arbitrary pointer;
callers and bindings must uphold storage lifetime and backing-store rules.

## Aliasing and in-place processing

Input and output ranges are considered non-aliasing by default. A processor
may read its input and write a distinct output buffer. Overlap between
input, output, or channel planes is invalid unless the processor explicitly
declares the exact supported in-place/overlap mode. Merely sharing one
allocation does not make overlapping ranges safe.

Processor capabilities must state whether they support exact in-place
operation (same logical frames and sample addresses), partial overlap, or
neither. The safe default is exact in-place only when explicitly declared;
partial overlap remains forbidden unless a processor documents its
direction and behavior. The pipeline checks these capabilities before
processing and may allocate or copy into a distinct buffer when required.
The contract does not promise zero-copy operation.

## Conversion and copying

Copy or convert when a producer's layout, representation, alignment,
mutability, or lifetime cannot satisfy the next consumer's declared
requirements. Layout conversion must preserve frame order and channel
identity. Representation conversion must follow explicit scaling and
rounding rules from the format contract. Never solve an incompatibility by
silently changing channel order, truncating frames, or treating bytes as a
different scalar type.

An adapter may borrow a caller buffer only for a synchronous operation with
documented lifetime and access permissions. Asynchronous work must either
take an explicit ownership/retention reference or copy the data before the
borrow ends. Bindings must ensure their runtime backing store stays alive
for the full borrow; otherwise they must copy.

## Examples

### Valid

- Three interleaved stereo float frames, frame count 3, capacity 3,
  stride 2 scalars, correctly aligned storage of at least 24 bytes.
- Three planar stereo float frames, one plane per channel, each with
  stride 1 scalar and at least 12 bytes available per plane.
- Empty stereo buffer with frame count and capacity 0, valid sample rate
  and representation, and no dereference of a null data pointer.
- A read-only input view of two frames sliced from frames 1 through 2
  where the original frame count is 3.

### Invalid

- Frame count 4 with capacity 3, or a computed plane extent beyond its
  backing allocation.
- `first_frame` greater than the frame count, or a slice whose count exceeds
  `frame_count - first_frame`.
- A scalar offset or byte-size calculation that overflows its integer type.
- A misaligned address for the declared scalar representation.
- A writable output descriptor pointing to read-only storage, or overlapping
  input/output ranges passed to a processor that has no overlap capability.
- A retained view used after its owner was moved, resized, or destroyed.

Concrete public descriptor fields, ABI widths, result-buffer release APIs,
and processor capability declarations remain for issues #11 and #15. This
contract does not choose an allocator, buffer class, SIMD implementation,
or language-specific array wrapper.
