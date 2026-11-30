# Wire envelope (v2)

`pyfmi_interop.wire` defines the framing around an opaque payload: a fixed
56-byte header, a payload, and two CRC32 checks. The payload schema and its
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
`tcp`, `unix`) carry whole frames; see [Transport seam](#transport-seam).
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
| 0 | `opaque` | caller-defined bytes; the `opaque` backend |
| 1 | `protobuf` | a `<Model>Payload` protobuf message; the `protobuf` backend |
| 2 | `packed` | the deterministic little-endian packed layout; the `packed` backend |

The tag is exposed on the decoded frame (`DecodedFrame.header.payload_format`
in Python, `DecodedFrame.frame.header.payload_format` in C++) as an enum. Any
other value is `UnsupportedPayloadFormat`. Both encoders default to `0`
(opaque); a generated codec passes `1` (protobuf) or `2` (packed) explicitly.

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
supported (expected 2)`). There is no dual-version decoder: both ends must be
upgraded together. The `model_id` domain separator moved to v2 with the same
bump, so a v1 identity and a v2 identity can never be confused.

## Model id derivation

`model_id(model)` returns the first 8 bytes of SHA-256 over this exact byte
sequence (the domain separator is `model-id.v2`):

1. the domain separator `b"pyfmi_interop.model-id.v2\x00"`;
2. `model.name` encoded as UTF-8, followed by one NUL byte (`b"\x00"`);
3. for each signal ordered by `(value_reference, name)`, one record:
   `value_reference` as uint32 little-endian, then `DataType.number` as uint8
   (`struct.pack("<IB", ...)`).

The identity is the wire interface and nothing else. Direction, names other
than the model name, units, rates, capacities, initial values, and the step size
are **not** part of the id. Adding, removing, renumbering, or retyping a signal
or changing the model name changes the id; changing a step size or a declared
rate does not.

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

Model `demo`, step size `0.01`, signals `alpha` (id 1, real/output) and `beta`
(id 2, integer/input). Instance 7, sequence 42, timestamp
`1_700_000_000_000_000_000` ns, payload format opaque (the encoder default), payload `b"hello"`:

```
50464d49 0200 3800 d6b64a33d05b491b
07000000 2a00000000000000 00002a36fe9c9717
05000000 86a61036 0000 0000 00000000 630bef06
68656c6c6f
```

| Bytes | Field | Value |
| --- | --- | --- |
| `50464d49` | magic | `PFMI` |
| `0200` | wire version | 2 |
| `3800` | header size | 56 (0x38) |
| `d6b64a33d05b491b` | model id | derived, see above |
| `07000000` | instance | 7 |
| `2a00000000000000` | sequence | 42 |
| `00002a36fe9c9717` | timestamp | 1 700 000 000 000 000 000 ns |
| `05000000` | payload length | 5 |
| `86a61036` | payload CRC32 | `zlib.crc32(b"hello")` |
| `0000` | payload format | opaque |
| `0000` | flags | 0 |
| `00000000` | reserved | 0 |
| `630bef06` | header CRC32 | over bytes `0..51` |
| `68656c6c6f` | payload | `hello` |

Empty payload for the same model and header values (format opaque):

```
50464d4902003800d6b64a33d05b491b070000002a0000000000000000002a36fe9c97170000000000000000000000000000000000ce540190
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
    virtual TransportStats stats() const;
};
```

`ByteSpan` is the C++17 non-owning byte view in place of `std::span`.

`send` returns false when the frame could not be accepted (the socket would
block, or no peer is known yet); the caller skips the frame. `receive` returns
the newest queued frame, discards older ones, and counts them as
`dropped_stale`; it never queues unboundedly. A backend that cannot honour its
configuration throws `TransportError` from `initialize`.

### URI grammar

Configuration is parsed in one place (`src/transport/src/transport_uri.cpp`):

```
loopback
udp://<bind-host>:<port>[?peer=<host>:<port>]
tcp://<bind-host>:<port>[?peer=<host>:<port>]
unix:///abs/path.sock[?peer=/abs/peer.sock]
unix://@name[?peer=@peer]
zmq://<bind-host>:<port>[?peer=<host>:<port>]&role=sender|receiver|adapter&topic=<16 hex>
```

`?` starts the first query option and `&` separates later options, so a `zmq`
URI with no peer uses `?role=...&topic=...`.

* `<port>` is decimal; `0` asks the OS for an ephemeral port.
* UDP: one datagram is one frame. Frames larger than 65507 bytes are rejected
  with `TransportError`; `SO_RCVBUF` is maximized and receive drains to the
  newest datagram. Without `peer=`, the backend sends to the last observed
  sender.
* Unix: `AF_UNIX` + `SOCK_DGRAM`, one datagram per frame, with the same
  send/receive and size rules as UDP (no stream framing). A pathname must be
  absolute; an abstract name starts with `@` and occupies the kernel namespace
  instead of the filesystem. Abstract names need no cleanup. In the FMU
  parameter interface the bare `bind_address`/`peer_address` values are
  `/abs/path.sock` and `@name` (the resolver prepends `unix://`). Before
  binding a pathname, an existing entry is unlinked **only if it is a socket**
  (a stale socket left by a crashed process); any other file is refused, so
  binding never clobbers it. `finalize()` closes the socket and unlinks the
  pathname it created.
* TCP: without `peer=` the backend listens and accepts one peer; with `peer=`
  it connects. The envelope is self-delimiting, so partial reads are buffered
  until the 56-byte header yields `payload_length` and the whole frame is
  present. A peer disconnect closes that connection without blocking the step.
* ZeroMQ: `zmq` is the fifth backend. `role` and `topic` are build-time
  metadata appended by the generator or facade, not user parameters, and are
  invalid on non-`zmq` schemes. `topic` is the 8-byte `wire.model_id` written
  as 16 lowercase hex characters. A sender PUB-binds and requires
  `bind_address`; a receiver SUB-connects and requires `peer_address`, leaving
  `bind_address` unused (`0.0.0.0:0`); an adapter PUB-binds and SUB-connects
  and requires both. One ZMQ message is the multipart pair `[8-byte topic
  frame, unchanged wire frame]`; sending is non-blocking and latest-wins, and
  no backend reads a clock.
* IPv6 literals use brackets (`[::1]:port`); the POSIX reference backend
  currently implements IPv4 sockets.

Transport configuration comes only from build-time metadata (role,
serialization, model-id topic, generated parameter lookup) and the FMU
parameter interface (`transport`, `bind_address`, `peer_address`,
causality=parameter, variability=fixed, initial=exact). The process environment
is never read. A missing or empty `transport` value for a non-`none` role is an
error at `fmi2ExitInitializationMode`, never a loopback default. `none` is not
a backend; a model whose role is `none` never opens a transport. Endpoints stay
out of SSD/SSP so the SSP remains portable, and the SSV parameter set supplies
runtime values.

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
| `frames_received` | frames returned by `receive()` |
| `crc_errors` | frames dropped for a header or payload CRC failure |
| `format_errors` | frames dropped for an unknown tag, a serializer mismatch, or a bad payload |
| `model_id_mismatches` | frames dropped because the model id does not match |
| `dropped_stale` | older queued frames discarded in favour of a newer one |

The byte backends own the queue counters. `crc_errors`, `format_errors`, and
`model_id_mismatches` are recorded by the consumer (the FMI facade) after it
validates a received envelope; `record_crc_error()`, `record_format_error()`,
and `record_model_id_mismatch()` update them without changing the ABI.

### Roles and serialization

The generated model reports its role and codec through the optional
`WireModelCodec` interface (`src/runtime/include/pyfmi_interop/runtime/model_runtime.hpp`):

```cpp
enum class TransportRole { None, Sender, Receiver, Adapter };

class WireModelCodec {
    virtual TransportRole transport_role() const = 0;
    virtual wire::PayloadFormat payload_format() const = 0;
    virtual bool wire_model_id(std::array<std::uint8_t, 8>& out) const = 0;
    virtual bool encode_wire_payload(std::string&, std::string&) const = 0;
    virtual bool decode_wire_payload(std::string_view, std::string&) = 0;
};
```

`ModelRuntime::wire_codec()` returns the codec (the generated model returns
`this`); a model that returns `nullptr` keeps the historical step-only path.
The backend is chosen when the model is generated (`--serialization`), and the
generated codec returns that backend's format id: `protobuf` → `1`, `packed` →
`2`, `opaque` → `0`. No environment variable selects the serializer. On the
legacy `interop` FMI layer the CMake wire mode (`PYFMI_INTEROP_WIRE`) still
gates whether the protobuf codec translation unit is compiled; the generated
adapter compiles the codec its backend emits and does not depend on that mode.

`fmi2DoStep` then runs:

| Role | Order |
| --- | --- |
| `none` | step only (exactly the pre-transport behaviour) |
| `sender` | step → encode output values → frame → send (skipped if it would block) |
| `receiver` | receive newest → validate model id and payload format → apply input values → step; when no frame arrives, the previous input values stay |
| `adapter` | receive → apply → step → publish → send |

A frame with a bad CRC, a mismatched model id, a mismatched serializer, or a
payload the codec rejects is dropped and counted; the step continues with the
previous input values rather than failing or injecting NaN.

### Python reference subscriber

`pyfmi_interop.zmq_reference` is an optional Python reference for the `zmq`
transport; the `pyfmi-interop[zmq]` extra adds `pyzmq>=25`. It is not a
production transport and reads no clock.

On ZeroMQ one message is exactly two frames: frame 0 is the 8-byte model id
(the subscription topic) and frame 1 is one complete wire frame (56-byte
envelope plus payload), unchanged. There is no extra length prefix. A
`Subscriber` matches the topic and the decoded header's model id, then decodes
frame 1 with `pyfmi_interop.wire.decode`; a `Publisher` sends the pair
non-blocking and reports refusal instead of waiting.

The C++ `zmq` backend now exists in `src/transport/src/zmq_transport.cpp` and
is the authoritative runtime. This module exercises the same convention from
Python so downstream repositories can build Python subscribers.

## Schema bundle

Every packaged FMU carries the selected backend's schema next to its binary,
under `binaries/<platform>/`:

| Artifact | Shipped by | Purpose |
| --- | --- | --- |
| `<Model>.proto` | `protobuf` | proto3 payload schema; field numbers are the wire field numbers verbatim |
| `wire.json` | every backend | JSON descriptor of the model, its derived model id, and every signal |

The bundle is a pure projection of the model. Artifacts are emitted
byte-identically on repeated runs: JSON keys are sorted, floats use the
shortest round-tripping form, and neither artifact contains a timestamp or a
filesystem path. `wire.json` records the backend (`format`, `format_id`), the
schema format version, model name, GUID, model id as 16 hex characters (the
same 8-byte id the envelope carries), step size when the model has one, role,
`payload_message`, and `proto_package`, followed by the ordered `signals`
list. The legacy `interop` layer orders signals by `(value_reference, name)`
and writes each entry as `{id, name, field, wire, data_type, direction,
rate_hz, unit, capacity}` plus `rate_groups`; `id` is the FMI value reference.
The adapter layer orders signals by name with fields `1..n` and
writes each entry as `{field, value_reference, name, wire, data_type,
direction, rate_hz, unit, capacity}` plus a separate `parameters` list,
because parameters are FMI variables without wire fields.

The `.proto` declares `package pyfmi_interop.wire;`, a shared `Value` message
with a `oneof kind` (`double real`, `sint64 integer`, `bool boolean`,
`bytes string`), and one payload message per model. Each payload field uses the
signal's wire field number, so ids are never renumbered and gaps stay
gaps on the legacy layer; adapter fields are contiguous `1..n`. The message
reserves protobuf's internal range `19000 to 19999`; it does
not reserve the gaps between used ids. Each field carries a comment with the
signal name, type, direction, rate (base or Hz), unit (or `unspecified` /
`dimensionless`), and string capacity in bytes.

A third-party decoder needs only the packaged files: read `<Model>.proto` (or
compile it once) to learn the payload message name and field numbers, then read
`wire.json` to map each field id to its name, type, direction, rate, unit, and
string capacity. No Python package, SysML model, or IR file is required. The
`.proto` is a shipped artifact: a `raw` build never needs `protoc`, while a
`protobuf` build consumes the same emitted file at configure/build time (see
below). A signal that cannot be projected (an illegal protobuf field
identifier, a duplicate id, a non-finite number) raises `ProjectionError`
during packaging; it is never silently dropped.

## C++ end

The C++ implementation matches Python byte for byte. It uses the same
`<4sHH8sIQQIIHHI` field order and widths, little-endian integers, `crc32` with
the reflected IEEE 802.3 polynomial and init/xorout `0xFFFFFFFF`, the same
model-id domain separator and `<d`/`<IB` record layout, magic `PFMI`, version
`2`, and header size `56`. The CRC over `"123456789"` is `0xCBF43926`.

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
| `src/transport/include/pyfmi_interop/transport/zmq_transport.hpp` | ZeroMQ backend: PUB bind and/or SUB connect, multipart topic + wire frame |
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
The C++ `model_id` reproduces the Python digest for `demo`
(`d6b64a33d05b491b`) and `demo_model` (`068406171f053c51`); this parity is
asserted in `src/runtime/tests/test_wire.cpp`.

### Wire mode option

`PYFMI_INTEROP_WIRE` is a string cache variable with values `protobuf` and
`raw`. When it is empty (the default) CMake selects `protobuf` if libprotobuf
and `protoc` are found, otherwise `raw`, and prints the choice. The resolved
value is exposed as:

* the `PYFMI_INTEROP_WIRE_MODE` cache variable;
* the `PYFMI_INTEROP_WIRE_MODE` target property;
* the public compile definition `PYFMI_INTEROP_WIRE_PROTOBUF=1` or
  `PYFMI_INTEROP_WIRE_RAW=1`.

The logic lives in `cmake/wire.cmake` and is included by the top-level
`CMakeLists.txt` and by every generated model project. `protobuf` requires
libprotobuf and `protoc`; selecting it without them is a configure error rather
than a silent fallback. `raw` is fully supported and keeps the envelope
payload-agnostic: caller bytes are carried unchanged with payload format `0`.
This mode governs the native runtime and the legacy `interop` FMI layer; the
adapter selects its codec at generation with `--serialization`
(`protobuf`, `packed`, or `opaque`) and does not branch on the mode.

### Build both modes

```bash
cmake -S . -B build -DPYFMI_INTEROP_WIRE=protobuf
cmake --build build -j
ctest --test-dir build --output-on-failure

cmake -S . -B build-raw -DPYFMI_INTEROP_WIRE=raw
cmake --build build-raw -j
ctest --test-dir build-raw --output-on-failure
```

In `protobuf` mode a generated model compiles its emitted `<Model>.proto` with
`protoc` into a `<model>_proto` static target and compiles `model_wire.cpp`.
That translation unit maps the typed signal members to and from the generated
`<Model>Payload` through the protobuf reflection API; the runtime never
hand-rolls protobuf bytes. It also exposes `encode_wire_frame` /
`decode_wire_frame`, which wrap the payload in the runtime envelope. In `raw`
mode `model_wire.cpp` is not compiled.

The generated project also builds `wire_conformance`, which prints the hex of
one frame encoded from the reset state. `tests/test_wire_conformance.py` builds
the same model, encodes the equivalent payload with the Python protobuf
runtime, and asserts the two frames are byte-identical, for example:

```text
50464d49020038000d82b76145f42ca2
070000002a0000000000000000002a36fe9c9717
24000000a3cc6f060100000000000000
428ddc7e
0a0909000000000000f83f1204220268691a021801220210042a09090000000000000000
```
