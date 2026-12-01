---
id: INFO-014
type: info
title: ZeroMQ backend
summary: The zmq backend moves frames as a two-frame multipart message over topic-prefixed PUB/SUB sockets, with URI grammar and subscription resend.
date: 2026-12-01
status: current
---

# ZeroMQ backend

## Purpose

The backend implementer adding ZeroMQ needs its socket shapes and channel metadata in one place; without it, role, mode, and topic leak into the codec and the generic transport leaf.

---

A `zmq` message is one multipart pair `[8-byte topic frame, wire frame]`, sent non-blocking with latest-wins delivery. Its URI is
`zmq://<bind-host>:<port>[?peer=<host>:<port>]&role=sender|receiver|adapter&mode=fan-out|fan-in&topic=<16 hex>`.
`role`, `mode`, and `topic` are channel metadata, invalid on non-`zmq` schemes; `topic` is the 8-byte `wire.model_id` as 16 hex.

| Mode | Sender / adapter | Receiver |
| --- | --- | --- |
| `fan-out` | PUB bind | SUB connect |
| `fan-in` | PUB connect | XSUB bind, resend subscription |

`fan-in` uses `XSUB` because a bound `SUB` receives nothing; the binding receiver re-sends `b"\x01" + topic` on attach, since libzmq never replays a late subscription. A binding end takes `bind_address`, a connecting end `peer_address`.

- The C++ backend is selected by CMake `PYFMI_INTEROP_WITH_ZMQ=AUTO|ON|OFF` (`cmake/zeromq.cmake:3`).
- A packaged `zmq` FMU needs libzmq on the target (`README.md:53-56`).
- Both modes are best-effort PUB/SUB with no delivery, ordering, or replay guarantee (`docs/architecture.md:212`).
