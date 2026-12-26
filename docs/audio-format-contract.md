# Decoded audio format and metadata contract

This proposal describes decoded audio presented to the engine. A file
container and codec describe how audio is stored or encoded; the format
below describes the samples after decoding. Container duration, compressed
byte length, and decoded frame count are not interchangeable.

## Fields

| Field | Unit or representation | Required? | Validity and meaning |
| --- | --- | --- | --- |
| Sample rate | Frames per second (Hz), positive integer | Yes for decoded audio | Must be greater than zero and representable by the selected API type. Zero is invalid, not “unknown.” |
| Sample representation | Explicit supported scalar format, such as normalized 32-bit float or signed 16-bit integer | Yes | Must be recognized and supported at the receiving boundary. “Unknown” is not a usable decoded representation. This proposal does not promise that every example format will be implemented. |
| Channel count | Channels per frame, positive integer | Yes | Must be greater than zero and agree with the channel map when one is supplied. |
| Channel map | Ordered speaker/channel identifiers, one per channel | Optional only where the boundary explicitly permits it | When present, must contain exactly the channel count and no duplicate or invalid identifiers. If absent for a multi-channel stream, speaker semantics are unknown; do not guess a conventional order. |
| Frame count | Complete frames, non-negative integer | Required for a finite decoded buffer; optional for a stream whose total is not yet known | Zero is valid for an empty buffer. A frame contains one scalar sample per channel. An unknown total is distinct from zero. |
| Duration | Seconds, derived as frame count / sample rate | Derived, not independently required | Available only when both total frame count and sample rate are known. Avoid storing a separately rounded duration as authoritative metadata. |
| Source encoding/container | Named source format, if known | Optional | Describes the encoded source, not the decoded sample representation. Preserve only when reported reliably by the decoder. |
| Source identity | Caller-provided URI/path or opaque identifier | Optional | Descriptive only. It is not proof of file type or a trusted filesystem path; the I/O layer validates access. |
| Timestamp/origin | Source time in seconds or a clearly defined clock domain | Optional | Include only when the source supplies a meaningful value and the clock basis is stated. Missing is not zero. |

All size calculations involving frames, channels, and scalar width must be
checked for overflow before allocation or pointer arithmetic. Exact storage
types and descriptor widths belong in the buffer and C API proposals
(issues #8 and #15).

## Sample values, normalization, and byte order

The decoded scalar representation is explicit and applies to every channel
in a buffer. For a normalized floating-point representation, the intended
signal range is conventionally `[-1, 1]`; values outside that range may
still occur in processing and must not be silently clamped by metadata
conversion. Integer PCM has a representation-specific range. Conversion
between integer and floating-point values must state its scaling and
rounding rules at the conversion boundary; do not infer a range from the
container name alone.

Endianness is relevant when reading or writing serialized bytes. Decoders
must interpret source byte order and produce scalar values in the host's
native representation before exposing decoded buffers. Encoders perform
the corresponding conversion to the target byte order. A decoded buffer
contract should not label host memory as little- or big-endian serialized
data. The exact supported scalar formats and conversion policy remain
implementation decisions.

## Channels and frames

A frame is the set of simultaneous samples across all channels. Mono has
one sample per frame; stereo has two. The channel map, when available,
describes the semantic identity and order of those values. For example,
two channels explicitly mapped as left then right mean that scalar index 0
is left and index 1 is right for each frame. Layout in memory (interleaved
or planar) is a separate buffer-contract decision in issue #8.

For a stream with multiple channels and no reliable map, preserve the
channel count but report the map as unknown. A consumer that requires
speaker-specific processing must reject or ask the caller to supply a map;
it must not silently label channels based only on their count. A supplied
map whose length differs from the channel count is invalid. An unsupported
or contradictory map is also invalid at that boundary, with the reason
reported through the error contract in issue #13.

## Examples

### Mono, finite input

Suppose a decoder reports 44,100 Hz, one channel, and 44,100 decoded
frames. The duration is exactly one second. If the decoder identifies the
single channel as a specific speaker position, that one-entry map is kept;
otherwise the count is still valid and the channel identity remains
unknown. A zero-frame mono buffer is valid and has zero duration when its
sample rate is valid.

### Stereo, finite input

Suppose a decoder reports 48,000 Hz, two channels, a left/right map, and
96,000 frames. The decoded duration is `96,000 / 48,000 = 2` seconds. The
data contains 192,000 scalar values regardless of whether the buffer
contract later selects interleaved or planar storage. The encoded file's
byte size does not determine this frame count.

### Streaming input with unknown total length

A live or incrementally decoded stream can report 48,000 Hz, two channels,
and a known or unknown channel map while its total frame count is unknown.
Each delivered block still has a concrete frame count. The stream's total
duration remains unknown until end-of-stream, at which point the accumulated
frame count can be reported if it is representable. An unknown total must
not be encoded as zero; zero means the stream is known to contain no frames.

If a source's duration estimate is available but not exact, it is separate
optional source metadata and must not replace the authoritative decoded
frame count. If frame count cannot be represented, report an overflow or
unsupported-size error rather than wrapping it.

## Fixed internal representation versus boundary negotiation

Two approaches are possible:

- **One fixed internal representation:** simplifies processor contracts,
  tests, and conversion rules, but may require conversion at input and
  output boundaries and can discard precision if chosen poorly.
- **Negotiated representations:** can avoid unnecessary conversions and
  retain source precision, but expands every processor's supported-format
  combinations and complicates buffer, binding, and compatibility
  contracts.

For the first implementation, prefer a small, explicitly documented
internal representation set and convert at source/output boundaries when
needed. Keep the set open until dependency and processor constraints are
reviewed. A boundary must reject a representation it cannot decode,
convert, or process; it must not reinterpret bytes as a different type.
Whether later processors negotiate a subset of representations is deferred
to issues #8, #10, and #11.

## Validation and errors

Validate metadata when a source is opened and whenever a new block can
change its format. Reject zero sample rates, zero channels, unsupported
representations, invalid map values, map/count mismatches, impossible
frame counts, and arithmetic overflow. Do not convert invalid values into
defaults that change meaning.

Unknown optional metadata is not an error: preserve it as absent/unknown
and continue if the operation does not require it. Required decoded fields
that are absent, or values that contradict each other, are invalid. If
multi-channel speaker semantics are required and the map is missing, return
a specific validation failure or require an explicit caller-provided map.
If the representation is unsupported, return an unsupported-format status
that identifies the representation when possible. Do not silently drop
channels, reorder them, clamp samples, or substitute a format. Status
categories and diagnostic lifetime are defined separately by issue #13.

The decoder owns interpretation of source encoding and byte order. The
engine owns validation of the decoded descriptor before processing. The
output adapter validates whether it can encode the requested output
representation and channel map. This proposal does not select codecs,
implement parsing, resample audio, or promise a particular list of
supported formats.
