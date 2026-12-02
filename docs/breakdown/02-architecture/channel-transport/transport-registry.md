---
id: INFO-008
type: info
title: Transport registry and endpoint ownership
summary: The five transport names, which parameter binds or connects, and the single-frame ZMQ topic filter.
date: 2026-12-02
status: current
---

# Transport registry and endpoint ownership

## Purpose

The maintainer changing a backend or endpoint rule uses this node to see the registered names, which parameter binds or connects, and how ZMQ filters frames; without it, a missing endpoint looks like a silent loopback success.

---

A transport is selected at run time from the `transport` parameter by name; `loopback`, `udp`, `tcp`, `unix`, and `zmq` are registered, and an unknown or empty value for a non-`none` role fails `fmi2ExitInitializationMode` rather than defaulting to loopback (`CP-010`, `CP-014`). `local_address` always binds; `peer_address` always connects. Ownership is a deployment fact, not a build property.

| Transport | Requires | Endpoint rule |
|---|---|---|
| `loopback` | nothing | in-process, takes no endpoint |
| `udp`, `tcp`, `unix` | `local_address` | `peer_address` optional; a Unix address is an absolute path or `@name` |
| `zmq` one-way | exactly one of local/peer | local binds this side, peer connects to the peer's bound endpoint |
| `zmq` adapter | both | binds PUB on `local_address`, connects SUB to `peer_address` |

ZMQ is single-frame PUB/SUB. A sender has a PUB socket, a receiver a SUB socket, and an adapter both (`INFO-006`). One ZMQ message is the unchanged wire frame; the SUB filter is the frame's leading 8-byte model-id prefix, so the transport never parses frame bytes. There is no multipart topic frame, XSUB/XPUB socket, or monitor path.

Configuration comes only from build metadata (role, serialization, model-id topic, generated parameter lookup) and the FMU parameter interface. The process environment is never read. Endpoints stay out of SSD/SSP, and the SSV supplies them (`CP-003`, `CP-007`).
