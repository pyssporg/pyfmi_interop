---
id: INFO-006
type: info
title: Transport runtime
summary: src/runtime/ exposes one Transport interface and one registry; loopback lives there, and the UDP, TCP, Unix, and ZeroMQ backends live in src/transport/.
date: 2026-11-24
status: current
---

# Transport runtime

## Purpose

The runtime and backend maintainer separating frame movement from channel and payload decisions needs one sealed interface and one registry; without it, a new medium edits the scheduler and the codec.

---

`src/runtime/` exposes one `Transport` interface and one registry; the in-process loopback backend is always built there, and the UDP, TCP, Unix, and ZeroMQ backends are built into the separate static library `pyfmi_interop_transport` from `src/transport/`. The runtime interface is the FMU (`CP-004`).

- **Interface:** `initialize(const std::string& uri)`, `finalize`, `send`, `receive`, and `stats`; `send` takes a `ByteSpan` of one whole wire frame.
- **Non-blocking:** `send` returns false when the frame would block or no peer is known; `receive` returns an empty optional when no frame is queued, and each backend is latest-wins.
- **Registry:** `make_transport` resolves a scheme or URI scheme to one backend and `transport_names` returns the sorted names; an unknown scheme throws `TransportError` listing every registered name.
- **Byte transports:** `loopback`, `udp`, `tcp`, `unix`, and `zmq` name the carriers of a wire frame; the frame contract is `docs/wire.md`. The URI grammar is parsed in `src/transport/src/transport_uri.cpp`, and Unix is `AF_UNIX` + `SOCK_DGRAM`. The ZeroMQ specifics live in `INFO-014`.
- **Linkage:** backends register from static initializers, so a consumer links `libpyfmi_interop_transport.a` with whole-archive.
