# Wire envelope (v2)

`pyfmi_interop.core.wire` defines the framing around a caller-defined payload: a
fixed 56-byte header, a payload, and two CRC32 checks. The payload schema and its
generated bindings are a separate contract; this module never parses the
payload and has no protobuf dependency.

* The layout is **little-endian** and packed with `struct` (`<`), so there is
  no padding and no alignment requirement.
* `HEADER_SIZE = 56` and `WIRE_VERSION = 2`.
* Encoding is deterministic: equal model, payload, `instance`, `sequence`,
  `timestamp_ns`, and payload format produce byte-identical frames.
* The codec never reads the clock. `sequence` and `timestamp_ns` are always
  caller-supplied.

## Transport boundary

A frame is transport-independent bytes. Byte transports (`loopback`, `udp`,
`tcp`, `unix`, `zmq`) carry whole frames; see [Transport seam](#transport-seam).
Discovery, medium, and protocol semantics belong elsewhere and never change the
envelope.

## Byte layout

All multi-byte integers are unsigned little-endian.

| Offset | Width | Field | Type / value |
| ---: | ---: | --- | --- |
| 0 | 4 | magic | ASCII `PFMI` (`b"PFMI"`) |
| 4 | 2 | wire version | uint16, `2` |
| 6 | 2 | header size | uint16, `56` |
| 8 | 8 | model id | 8 raw bytes, derived below |
| 16 | 4 | instance id | uint32 |
| 20 | 8 | sequence | uint64 |
| 28 | 8 | timestamp | uint64 nanoseconds |
| 36 | 4 | payload length | uint32, bytes |
| 40 | 4 | payload CRC32 | uint32 over payload bytes only |
| 44 | 2 | payload format | uint16: `0` opaque, `1` protobuf, `2` packed |
| 46 | 2 | flags | uint16, must be `0` |
| 48 | 4 | reserved | uint32, must be `0` |
| 52 | 4 | header CRC32 | uint32 over header bytes `0..51` |
| 56 | *n* | payload | bytes, `n` = payload length |

The header CRC field is the last header field, so it is never part of its own
input. The payload CRC is computed before the header and is carried as a normal
header field. `flags` and `reserved` are reserved for future versions and must
be zero; a v2 reader rejects any other value.

The equivalent Python packing is:

```python
header_prefix = struct.pack(
    "<4sHH8sIQQIIHHI",
    b"PFMI", 2, 56, model_id, instance, sequence, timestamp_ns,
    len(payload), payload_crc32, payload_format, 0, 0,
)
header_crc32 = zlib.crc32(header_prefix) & 0xFFFFFFFF
frame = header_prefix + struct.pack("<I", header_crc32) + payload
```

`decode` also rejects a buffer that holds more bytes than the declared frame
(`TrailingBytes`) so one buffer cannot silently contain two frames.

### Payload format

The envelope never interprets the payload, but it tags what the sender wrote so
the receiver can reject a mismatched serializer before parsing:

| Value | Name | Meaning |
| ---: | --- | --- |
| 0 | `opaque` | caller-defined bytes; raw/legacy tag, with no supported generated backend |
| 1 | `protobuf` | a generated protobuf payload message named from the model interface; the `protobuf` backend |
| 2 | `packed` | the deterministic little-endian packed layout; the `packed` backend |

The tag is exposed on the decoded frame (`DecodedFrame.header.payload_format`
in Python, `DecodedFrame.frame.header.payload_format` in C++) as an enum. Any
other value is `UnsupportedPayloadFormat`. Both encoders default to `0`
(opaque); a generated codec passes `1` (protobuf) or `2` (packed) explicitly.
Format `0` remains valid on the wire for raw/legacy callers, but no generated
backend emits it.

### Rejection rules

A v2 decoder rejects, in this order:

1. a buffer shorter than 56 bytes (`TruncatedFrame`);
2. magic other than `PFMI` (`InvalidMagic`);
3. a wire version other than `2` (`UnsupportedWireVersion`);
4. a header size other than `56` (`InvalidHeaderSize`);
5. nonzero flags (`NonZeroFlags`) or reserved (`NonZeroReserved`);
6. a header CRC mismatch (`HeaderChecksumError`);
7. an unknown payload format (`UnsupportedPayloadFormat`);
8. a payload length that overflows uint32 or a frame shorter than declared
   (`LengthOverflow`);
9. trailing bytes (`TrailingBytes`);
10. a payload CRC mismatch (`PayloadChecksumError`).

Header and payload CRC failures have distinct errors; `ChecksumError` remains
the shared parent.

### Compatibility with v1 readers

The layout is intentionally incompatible. A v1 reader sees wire version `2`
at offset 4 and raises `UnsupportedWireVersion`; it never misreads a v2 frame
as v1. A v2 reader likewise rejects a v1 frame (`wire version 1 is not
supported (expected 2)`). There is no dual-version decoder: both codec
implementations must be upgraded together, and neither is a runtime endpoint.
The model-id domain separator moved to v3 independently of the wire version, so
a v2 identity and a v3 identity can never be confused.

## Model id derivation

`model_id(model)` returns the first 8 bytes of SHA-256 over this exact byte
sequence (the domain separator is `model-id.v3`):

1. the domain separator `b"pyfmi_interop.model-id.v3\x00"`;
2. `model.name` encoded as UTF-8, followed by one NUL byte (`b"\x00"`);
3. for each **wire** signal ordered by `(fmi_value_reference, name)`, one
   record: the signal name encoded as UTF-8 followed by one NUL byte, the
   direction number as uint8, the FMI value reference as uint32 little-endian,
   and `DataType.number` as uint8.

Parameters and addon outputs are excluded. The identity therefore covers the
model name and every wire signal's name, direction, FMI value reference, and
data type. A rename, direction change, renumbering, or retype changes the id;
units, rates, string capacities, initial values, and the step size do not. A
parameter change that shifts a wire signal's FMI value reference does move the
id.

## CRC-32 definition

Both checks use the standard CRC-32/ISO-HDLC (IEEE 802.3), exactly what
Python's `zlib.crc32` and C's `crc32` compute:

| Parameter | Value |
| --- | --- |
| Width | 32 |
| Polynomial | `0x04C11DB7` (reflected `0xEDB88320`) |
| Initial value | `0xFFFFFFFF` |
| Input reflection (refin) | yes |
| Output reflection (refout) | yes |
| Final XOR (xorout) | `0xFFFFFFFF` |
| Check value for `"123456789"` | `0xCBF43926` |

* **Payload CRC32** covers the payload bytes only.
* **Header CRC32** covers header bytes `0..51` inclusive (magic through
  reserved), excluding itself and the payload.

## Error taxonomy

All derive from `WireError`; `decode` never raises a bare `struct.error`.

| Exception | Raised when |
| --- | --- |
| `WireError` | base class for every envelope failure |
| `InvalidMagic` | bytes `0..3` are not `PFMI` |
| `UnsupportedWireVersion` | wire version is not `2` |
| `InvalidHeaderSize` | header size is not `56` |
| `UnsupportedPayloadFormat` | payload format is not 0, 1, or 2 |
| `NonZeroFlags` | the flags field is not zero |
| `NonZeroReserved` | the reserved field is not zero |
| `TruncatedFrame` | buffer is shorter than the fixed 56-byte header |
| `LengthOverflow` | declared payload length overflows uint32, or the declared frame extends past the buffer |
| `TrailingBytes` | buffer holds more bytes than the declared frame |
| `ChecksumError` | base class for CRC failures |
| `HeaderChecksumError` | header CRC32 mismatch |
| `PayloadChecksumError` | payload CRC32 mismatch |
| `FieldRangeError` | an `encode` argument does not fit its field |

## Worked example

Model `demo`, step size `0.01`, signals `alpha` (id 1, real/output, FMI value
reference 0) and `beta` (id 2, integer/input, FMI value reference 1). Instance
7, sequence 42, timestamp `1_700_000_000_000_000_000` ns, payload format opaque
(the encoder default), payload `b"hello"`:

```
50464d49 0200 3800 65f40c247ce0886b
07000000 2a00000000000000 00002a36fe9c9717
05000000 86a61036 0000 0000 00000000 69f7a700
68656c6c6f
```

| Bytes | Field | Value |
| --- | --- | --- |
| `50464d49` | magic | `PFMI` |
| `0200` | wire version | 2 |
| `3800` | header size | 56 (0x38) |
| `65f40c247ce0886b` | model id | derived, see above |
| `07000000` | instance | 7 |
| `2a00000000000000` | sequence | 42 |
| `00002a36fe9c9717` | timestamp | 1 700 000 000 000 000 000 ns |
| `05000000` | payload length | 5 |
| `86a61036` | payload CRC32 | `zlib.crc32(b"hello")` |
| `0000` | payload format | opaque |
| `0000` | flags | 0 |
| `00000000` | reserved | 0 |
| `69f7a700` | header CRC32 | over bytes `0..51` |
| `68656c6c6f` | payload | `hello` |

Empty payload for the same model and header values (format opaque):

```
50464d490200380065f40c247ce0886b070000002a0000000000000000002a36fe9c971700000000000000000000000000000000c4a84996
```

## Transport seam

The runtime ships a byte-frame `Transport` interface, a static registry, and
five backends (loopback, UDP, TCP, Unix datagrams, and ZeroMQ). All calls are
non-blocking; the step loop never waits for a peer.

### Interface

```cpp
class Transport {
public:
    virtual void initialize(const std::string& uri);
    virtual void finalize();
    virtual bool send(ByteSpan frame) = 0;
    virtual std::optional<std::vector<std::byte>> receive() = 0;
    virtual void receive_available(std::vector<std::vector<std::byte>>& out);
    virtual TransportStats stats() const;
};
```

`ByteSpan` is the C++17 non-owning byte view in place of `std::span`.

`send` returns false when the frame could not be accepted (the socket would
block, or no peer is known yet); the caller skips the frame. `receive` returns
the oldest queued frame and leaves younger frames queued; it never discards a
queued frame. The runtime delivery strategy decides whether to apply the newest
frame (`latest`), apply one oldest frame per step (FIFO), or drop according to
the queue policy. A backend that cannot honour its configuration throws
`TransportError` from `initialize`.

### URI grammar

Configuration is parsed in one place (`src/transport/src/transport_uri.cpp`):

```
loopback
udp://<local-host>:<port>[?peer=<host>:<port>]
tcp://<local-host>:<port>[?peer=<host>:<port>]
unix:///abs/path.sock[?peer=/abs/peer.sock]
unix://@name[?peer=@peer]
zmq://<local-host>:<port>[?peer=<host>:<port>]&role=sender|receiver|adapter&mode=single|fan-out|fan-in&topic=<16 hex>
```

`?` starts the first query option and `&` separates later options, so a `zmq`
URI with no peer uses `?role=...&mode=...&topic=...`.

* `<port>` is decimal; `0` asks the OS for an ephemeral port.
* UDP: one datagram is one frame. Frames larger than 65507 bytes are rejected
  with `TransportError`; `SO_RCVBUF` is maximized and receive drains to its
  internal queue in arrival order. Without `peer=`, the backend sends to the
  last observed sender.
* Unix: `AF_UNIX` + `SOCK_DGRAM`, one datagram per frame, with the same
  send/receive and size rules as UDP (no stream framing). A pathname must be
  absolute; an abstract name starts with `@` and occupies the kernel namespace
  instead of the filesystem. Abstract names need no cleanup. In the FMU
  parameter interface the bare `local_address`/`peer_address` values are
  `/abs/path.sock` and `@name` (the resolver prepends `unix://`). Before
  binding a pathname, an existing entry is unlinked **only if it is a socket**
  (a stale socket left by a crashed process); any other file is refused, so
  binding never clobbers it. `finalize()` closes the socket and unlinks the
  pathname it created.
* TCP: without `peer=` the backend listens and accepts one peer; with `peer=`
  it connects. The envelope is self-delimiting, so partial reads are buffered
  until the 56-byte header yields `payload_length` and the whole frame is
  present. A peer disconnect closes that connection without blocking the step.
* ZeroMQ: `zmq` is the fifth backend. `role`, `mode`, and `topic` are channel
  metadata baked in at build time by the generator or facade, not user
  parameters, and are invalid on non-`zmq` schemes; `topic` is the 8-byte
  `wire.model_id` written as 16 lowercase hex characters. In `single` and
  `fan-out` the sender (and adapter) PUB-binds and the receiver SUB-connects;
  in `fan-in` the sender PUB-connects and the receiver XSUB-binds and resends
  its subscription on connect. A local end takes `local_address`, a peer end
  takes `peer_address`. One ZMQ message is the multipart pair `[8-byte topic
  frame, unchanged wire frame]`; sending is non-blocking, and no backend reads
  a clock.
* IPv6 literals use brackets (`[::1]:port`); the POSIX reference backend
  currently implements IPv4 sockets.

Transport configuration comes only from build-time metadata (role, mode,
serialization, model-id topic, generated parameter lookup) and the FMU
parameter interface (`transport`, `local_address`, `peer_address`,
`failure_strategy`, causality=parameter, variability=fixed, start values as
defaults). The process environment is never read. A missing or empty `transport`
value for a non-`none` role is an error at `fmi2ExitInitializationMode`, never a
loopback default. `none` is not a backend; a model whose role is `none` never opens a
transport. Endpoints stay out of SSD/SSP so the SSP remains portable, and the
SSV parameter set supplies runtime values. The four parameters are appended
after the interface signals when absent. Addon outputs such as `queue_depth` are
not transport parameters; they are appended after the parameters or reuse a
declared output.

### Registry

Backends register from static initializers:

```cpp
REGISTER_TRANSPORT("loopback", []() -> std::unique_ptr<Transport> {
    return std::make_unique<LoopbackTransport>();
});
```

`make_transport(name_or_uri)` selects by scheme (`loopback`, `udp`, `tcp`,
`unix`, `zmq`) and throws `TransportError` listing every registered name when
the scheme is unknown. `transport_names()` returns the sorted names. The UDP,
TCP, Unix, and ZeroMQ backends live in the static library
`pyfmi_interop_transport`, so consumers link that archive with whole-archive to
keep its registration objects.

### Stats

| Counter | Meaning |
| --- | --- |
| `frames_sent` | frames fully handed to the OS |
| `frames_received` | frames returned by `receive()` or `receive_available()` |
| `crc_errors` | frames dropped for a header or payload CRC failure |
| `format_errors` | frames dropped for an unknown tag, a serializer mismatch, or a bad payload |
| `model_id_mismatches` | frames dropped because the model id does not match |
| `dropped_stale` | reserved; the current backends never discard a queued frame, so it stays `0` |

The byte backends own the queue counters. `crc_errors`, `format_errors`, and
`model_id_mismatches` are recorded by the consumer (the FMI facade) after it
validates a received envelope; `record_crc_error()`, `record_format_error()`,
and `record_model_id_mismatch()` update them without changing the ABI.

### Roles, delivery, and serialization

The generated model reports its role, channel mode, queue and fill strategy, and
codec through the optional `WireModelCodec` interface
(`src/runtime/include/pyfmi_interop/runtime/model_runtime.hpp`):

```cpp
enum class TransportRole { None, Sender, Receiver, Adapter };
enum class ChannelMode { Single, FanOut, FanIn };
enum class QueueStrategy { Latest, FifoDropOldest, FifoDropNewest, FifoError };
enum class FillStrategy { LastValid, Null, Start, Error };

class WireModelCodec {
    virtual TransportRole transport_role() const = 0;
    virtual ChannelMode channel_mode() const noexcept { return ChannelMode::FanOut; }
    virtual QueueStrategy queue_strategy() const noexcept { return QueueStrategy::Latest; }
    virtual std::uint32_t queue_capacity() const noexcept { return 0; }
    virtual FillStrategy fill_strategy() const noexcept { return FillStrategy::LastValid; }
    virtual wire::PayloadFormat payload_format() const = 0;
    virtual bool wire_model_id(std::array<std::uint8_t, wire::kModelIdSize>& out) const = 0;
    virtual bool encode_wire_payload(std::string&, std::string&) const = 0;
    virtual bool decode_wire_payload(std::string_view, std::string&) = 0;
};
```

`ModelRuntime::wire_codec()` returns the codec (the generated model returns
`this`); a model that returns `nullptr` keeps the historical step-only path.
The backend is chosen when the model is generated (`--serialization`), and the
generated codec returns that backend's format id: `protobuf` → `1`, `packed` →
`2`. Format `0` is the raw/opaque tag and has no supported generated backend.
No environment variable selects the serializer.

`fmi2DoStep` then runs:

| Role | Order |
| --- | --- |
| `none` | step only |
| `sender` | step → apply fill if there was no set-value call → encode output values → frame → send (skipped if it would block) |
| `receiver` | drain the transport → apply newest (`latest`) or one oldest (FIFO) → apply fill on a gap → step; a queue receiver updates `queue_depth` |
| `adapter` | receive → apply → step → publish → send |

A frame with a bad CRC, a mismatched model id, a mismatched serializer, or a
payload the codec rejects is dropped and counted. Under `best-effort` the step
continues with the previous input values; under `strict` the step fails.
`latest` keep behavior, FIFO overflow behavior, and fill `error` are fatal under
both strategies.

## Schema bundle

Every packaged FMU carries the selected backend's schema next to its binary,
under `binaries/<platform>/`:

| Artifact | Shipped by | Purpose |
| --- | --- | --- |
| `<Model>.proto` | `protobuf` | proto3 payload schema; field numbers are the wire field numbers verbatim |
| `wire.json` | every backend | JSON descriptor of the model, its derived model id, and every wire signal |

The bundle is a pure projection of the model. Artifacts are emitted
byte-identically on repeated runs: JSON keys are sorted, floats use the
shortest round-tripping form, and neither artifact contains a timestamp or a
filesystem path. `wire.json` records the backend (`format`, `format_id`), the
schema format version, model name, GUID, model id as 16 hex characters (the
same 8-byte id the envelope carries), step size when the model has one,
`payload_message`, and `proto_package`, followed by the ordered `signals`
list. Role, mode, and topic are channel metadata baked into the transport URI;
they are not wire fields and never appear in `wire.json`.

Signals are ordered by wire field. Each entry is
`{id, name, field, wire, data_type, direction, rate_hz, unit, capacity}`;
`id` is the wire field (`1..n` over INPUT/OUTPUT signals in canonical name
order), `field` is the backend identifier, and `wire` is the endpoint
direction. Parameters and addon outputs never appear. The FMI value references
are a separate namespace and live in `modelDescription.xml`, not in
`wire.json`.

The `.proto` declares `package pyfmi_interop.wire;`, a shared `Value` message
with a `oneof kind` (`double real`, `sint64 integer`, `bool boolean`,
`bytes string`), and one payload message per model. Each payload field uses the
signal's wire field number, so fields are contiguous `1..n`. The message
reserves protobuf's internal range `19000 to 19999`. Each field carries a
comment with the signal name, type, direction, rate (base or Hz), unit (or
`unspecified` / `dimensionless`), and string capacity in bytes.

The packed payload is different: it concatenates wire signals in FMI
value-reference order with no tags or padding. A peer that uses `packed` must
reproduce that order and the per-type layout; a peer that uses `protobuf` reads
the shipped schema and maps field numbers to wire fields.

A third-party decoder needs only the packaged files: read `<Model>.proto` (or
compile it once) to learn the payload message name and field numbers, then read
`wire.json` to map each field id to its name, type, direction, rate, unit, and
string capacity. No Python package, SysML model, or IR file is required. A
signal that cannot be projected (an illegal protobuf field identifier, a
duplicate id, a non-finite number) raises `ProjectionError` during packaging;
it is never silently dropped.

## C++ end

The C++ implementation matches Python byte for byte. It uses the same
`<4sHH8sIQQIIHHI` field order and widths, little-endian integers, `crc32` with
the reflected IEEE 802.3 polynomial and init/xorout `0xFFFFFFFF`, the same
model-id domain separator and record layout, magic `PFMI`, version `2`, and
header size `56`. The CRC over `"123456789"` is `0xCBF43926`.

### Runtime files

| File | Purpose |
| --- | --- |
| `src/runtime/include/pyfmi_interop/runtime/wire.hpp` | `encode_frame` / `decode_frame`, `Header`, `Frame`, `PayloadFormat`, `ErrorCode` / `WireError`, `crc32`, `sha256`, `model_id` |
| `src/runtime/src/wire.cpp` | Packed little-endian envelope, CRC32/ISO-HDLC table, portable SHA-256 (no OpenSSL) |
| `src/runtime/include/pyfmi_interop/runtime/transport.hpp` | Byte-frame `Transport`, `TransportStats`, registry, `REGISTER_TRANSPORT` |
| `src/runtime/include/pyfmi_interop/runtime/loopback_transport.hpp` | In-process reference byte transport |
| `src/transport/include/pyfmi_interop/transport/transport_uri.hpp` | URI grammar shared by the UDP, TCP, Unix, and ZeroMQ backends |
| `src/transport/include/pyfmi_interop/transport/udp_transport.hpp` | One-datagram-per-frame UDP backend |
| `src/transport/include/pyfmi_interop/transport/tcp_transport.hpp` | Stream backend with envelope reassembly |
| `src/transport/include/pyfmi_interop/transport/unix_transport.hpp` | One-datagram-per-frame `AF_UNIX`/`SOCK_DGRAM` backend (pathname or abstract) |
| `src/transport/include/pyfmi_interop/transport/zmq_transport.hpp` | ZeroMQ backend: channel mode picks PUB bind / SUB connect or PUB connect / XSUB bind, multipart topic + wire frame |
| `src/runtime/include/pyfmi_interop/runtime/payload.hpp` | `PayloadCodec` interface plus the compile-time `payload_mode_name()` |
| `src/runtime/src/payload.cpp` | Reports the selected payload mode to dependents |

`ErrorCode` names mirror the Python taxonomy: `InvalidMagic`,
`UnsupportedWireVersion`, `InvalidHeaderSize`, `UnsupportedPayloadFormat`,
`NonZeroFlags`, `NonZeroReserved`, `TruncatedFrame`, `LengthOverflow`,
`TrailingBytes`, `HeaderChecksumError`, `PayloadChecksumError`, and
`FieldRangeError`, with `ChecksumError` as the shared CRC parent.
`encode_frame`/`decode_frame` return a result carrying the frame and a
`WireError`; they never throw. Decode checks in the same order as Python:
truncation, magic, version, header size, payload format, flags/reserved, header
CRC32, declared length, trailing bytes, payload CRC32.

The model id is derived with a small portable SHA-256 over the documented input.
Python pins the `demo` vector at `65f40c247ce0886b`
(`tests/core/test_wire.py`); the C++ implementation reproduces the same v3
record layout, and `src/runtime/tests/test_wire.cpp` pins its own
`demo_model` signal set at `21f94b8ffcd8e1d8`.
