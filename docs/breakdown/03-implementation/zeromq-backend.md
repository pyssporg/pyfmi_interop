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

`zmq` is the fifth transport. Its URI is
`zmq://<bind-host>:<port>[?peer=<host>:<port>]&role=sender|receiver|adapter&mode=fan-out|fan-in&topic=<16 hex>`.
`role`, `mode`, and `topic` are channel metadata, not user parameters, and are invalid on non-`zmq` schemes; `topic` is the 8-byte `wire.model_id` as 16 lowercase hex characters.

| Mode | Sender / adapter | Receiver |
| --- | --- | --- |
| `fan-out` | PUB bind | SUB connect |
| `fan-in` | PUB connect | XSUB bind, resend subscription |

`fan-in` uses `XSUB` because a bound `SUB` receives nothing; the binding receiver re-sends `b"\x01" + topic` whenever a peer attaches, since libzmq never replays a subscription to a late peer. A binding end takes `bind_address`, a connecting end `peer_address`. One ZMQ message is the multipart pair `[8-byte topic frame, unchanged wire frame]`, sent non-blocking with latest-wins delivery; no backend reads a clock. Both modes are best-effort, with no delivery, ordering, or replay guarantee beyond PUB/SUB. The optional C++ backend is selected by CMake `PYFMI_INTEROP_WITH_ZMQ=AUTO|ON|OFF`; a packaged `zmq` FMU needs the libzmq runtime on the target.
