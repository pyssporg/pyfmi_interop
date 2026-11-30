---
id: INFO-006
type: info
title: Transport runtime
summary: src/runtime/ exposes one Transport interface and one registry; loopback lives there, and the UDP, TCP, Unix, and ZeroMQ backends live in src/transport/.
date: 2026-11-24
status: current
---

# Transport runtime

`src/runtime/` exposes one `Transport` interface and one registry; the in-process
loopback backend is always built there, and the UDP, TCP, Unix, and ZeroMQ
backends are built into the separate static library `pyfmi_interop_transport`
from `src/transport/`. Protocol bindings are not part of this repository.

- **Interface:** `initialize(const std::string& uri)`, `finalize`, `send`,
  `receive`, and `stats`; `send` takes a `ByteSpan` of one whole wire frame and
  `receive` returns the newest queued frame as bytes.
- **Non-blocking:** `send` returns false when the frame would block or no peer
  is known; `receive` returns an empty optional when no frame is queued. The
  step loop never waits for a peer. Each backend keeps latest-wins semantics:
  `receive` discards older queued frames and counts them as `dropped_stale`.
- **Configuration:** transport configuration comes only from build-time
  metadata (role, serialization, model-id topic, generated parameter lookup)
  and the FMU parameter interface (`transport`, `bind_address`, `peer_address`,
  causality=parameter, variability=fixed, initial=exact). The process
  environment is never read. A missing or empty `transport` value for a
  non-`none` role is an error at `fmi2ExitInitializationMode`, never a loopback
  default. Endpoints stay out of SSD/SSP so the SSP remains portable; the SSV
  parameter set supplies runtime values.
- **Registry:** `make_transport` resolves a bare scheme or a URI scheme to one
  backend and `transport_names` returns the sorted names; an unknown scheme
  throws `TransportError` listing every registered name.
- **Loopback:** an in-process byte-frame transport for single-process tests; it
  needs no network or SDK.
- **Byte transports:** `loopback`, `udp`, `tcp`, `unix`, and `zmq` name the
  carriers of a wire frame; the frame contract is `docs/wire.md`. The URI
  grammar is parsed in `src/transport/src/transport_uri.cpp`.
- **Unix datagrams:** `unix` is `AF_UNIX` + `SOCK_DGRAM`, one datagram per
  frame. A pathname bind unlinks a stale entry only when it is a socket; an
  abstract `@name` lives in the kernel namespace and needs no cleanup.
- **ZeroMQ:** the fifth backend is `zmq`; its URI is
  `zmq://<bind-host>:<port>[?peer=<host>:<port>]&role=sender|receiver|adapter&topic=<16 hex>`.
  `role` and `topic` are build-time metadata appended by the generator or
  facade, not user parameters, and they are invalid on non-`zmq` schemes.
  `topic` is the 8-byte `wire.model_id` as 16 lowercase hex characters. A
  sender PUB-binds and requires `bind_address`; a receiver SUB-connects and
  requires `peer_address`, leaving `bind_address` unused (`0.0.0.0:0`); an
  adapter PUB-binds and SUB-connects and requires both. One ZMQ message is the
  multipart pair `[8-byte topic frame, unchanged wire frame]`, sent
  non-blocking with latest-wins delivery and no clock reads.
- **Build integration:** the native `zmq` backend is optional. CMake's
  `PYFMI_INTEROP_WITH_ZMQ=AUTO|ON|OFF` selects it, `ZMQ_ROOT` points at a
  non-system libzmq prefix, CI installs the libzmq development package, and a
  packaged `zmq` FMU needs the libzmq runtime on the target machine.
- **Linkage:** the UDP, TCP, Unix, and ZeroMQ backends register from static
  initializers, so a consumer links `libpyfmi_interop_transport.a` with
  whole-archive.
- **No fallback:** a missing backend or rejected configuration fails
  initialization; the runtime does not substitute loopback.
