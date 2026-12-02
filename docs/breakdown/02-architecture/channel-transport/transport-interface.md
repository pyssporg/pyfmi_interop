---
id: CP-010
type: capability
title: Transport interface
summary: The runtime transport and endpoint parameters select byte movement, peer count, and ownership; missing or unknown values fail initialization.
date: 2026-12-01
status: current
---

# Transport interface

## Purpose

The maintainer changing endpoint ownership uses this node to see which transport names exist, which parameter binds or connects, and when initialization fails; without it, a bad deployment looks like a silent loopback.

---

Transport carries frames and does not interpret the interface.

| Parameter | Selects | Values / meaning |
|---|---|---|
| `transport` | byte carrier | `loopback`, `udp`, `tcp`, `unix`, `zmq` |
| `local_address` | local bind endpoint | required by `udp`/`tcp`/`unix`; optional for ZMQ when `peer_address` is set |
| `peer_address` | peer connect endpoint | optional for `udp`/`tcp`/`unix`; required for a one-way ZMQ role when `local_address` is absent |

They lock after `fmi2ExitInitializationMode`. Transport is runtime data; role is build metadata (`CP-009`). Peer count, topology, and ownership are transport facts, not a build mode. Addon outputs are not transport parameters (`CP-013`).

`loopback` takes no endpoint. A ZMQ one-way role needs exactly one of the two addresses; an adapter needs both. `local_address` binds and `peer_address` connects for both sender and receiver, so ownership is deployment, not a role.

A missing required endpoint, an unknown name, an incompatible transport, or an unsupported peer arrangement fails `fmi2ExitInitializationMode` (`CP-014`). Endpoints stay out of SSD/SSP; SSV supplies them.
