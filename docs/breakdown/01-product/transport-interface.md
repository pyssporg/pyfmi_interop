---
id: CP-010
type: capability
title: Transport interface
summary: The runtime transport parameter and endpoint parameters select byte movement; missing or unknown values fail initialization.
date: 2026-12-01
status: current
---

# Transport interface

## Purpose

The integrator wiring an FMU to a peer uses this node to know which transport names exist, which endpoint values belong to deployment, and when initialization fails; without it, a bad deployment looks like a silent loopback.

---

Transport carries frames and does not interpret the interface.

| Parameter | Selects | Values / meaning |
|---|---|---|
| `transport` | byte carrier | `loopback`, `udp`, `tcp`, `unix`, `zmq` |
| `local_address` | local endpoint | required on the owner; optional on a ZMQ registering side |
| `peer_address` | peer endpoint | required on the registering side; optional where the transport can learn it |

They lock after `fmi2ExitInitializationMode`. Transport is runtime data; role and mode are build metadata (`CP-009`). Addon outputs are not transport parameters (`CP-013`).

`loopback` takes no endpoint. `udp`/`tcp`/`unix` require `local_address`; `peer_address` is optional. For `zmq`, ownership is orthogonal to mode: either publisher or subscriber may own the endpoint (`CP-009`).

| Endpoint owner | Owner uses | Peer uses |
|---|---|---|
| Publisher | `local_address` | `peer_address` |
| Subscriber | `peer_address` | `local_address` |

A missing endpoint on the owning side, an unknown name, or an incompatible transport fails `fmi2ExitInitializationMode` (`CP-014`). Endpoints stay out of SSD/SSP; SSV supplies them.
