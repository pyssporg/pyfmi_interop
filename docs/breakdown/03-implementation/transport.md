---
id: INFO-006
type: info
title: Transport runtime
summary: src/runtime/ exposes one Transport interface and one registry; loopback lives there, and the other backends live in src/transport/.
date: 2026-11-24
status: current
---

# Transport runtime

## Purpose

The runtime and backend maintainer separating frame movement from channel and payload decisions needs one sealed interface and one registry; without it, a new medium edits the scheduler and the codec.

---

`src/runtime/` exposes one `Transport` interface and one registry; loopback is always built there, and the other backends form the static library `pyfmi_interop_transport` in `src/transport/`. The runtime interface is the FMU (`CP-004`).

- Now: `Transport` exposes `initialize(const std::string& uri)`, `finalize`, `send`, `receive`, and `stats`; `send` takes a `ByteSpan` of one wire frame (`src/runtime/include/pyfmi_interop/runtime/transport.hpp:71-84`).
- Now: `send` returns false when it would block or no peer is known, `receive` returns an empty optional when empty, and each backend is latest-wins (`src/runtime/include/pyfmi_interop/runtime/transport.hpp:13-15`).
- Now: `make_transport` resolves a scheme or URI to one backend, `transport_names` returns sorted names, and an unknown scheme throws `TransportError` listing every registered name (`src/runtime/src/transport.cpp:45-71`, `src/runtime/include/pyfmi_interop/runtime/transport.hpp:104-108`).
- Now: the URI grammar is parsed in `src/transport/src/transport_uri.cpp:164`, Unix is `AF_UNIX` + `SOCK_DGRAM` (`src/transport/src/unix_transport.cpp:134`), and ZeroMQ specifics live in `INFO-014`.
- Done when: backends register from static initializers, so a consumer links `libpyfmi_interop_transport.a` with whole-archive (`CMakeLists.txt:29-42`); a new medium adds no scheduler or codec branch.
