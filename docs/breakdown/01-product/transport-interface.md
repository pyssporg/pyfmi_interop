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

The integrator wiring an FMU to a peer uses this node to know which transport names exist, which endpoint values belong to deployment, and when initialization fails.

---

Transport carries frames and does not interpret the interface.

| Parameter | Selects | Values / meaning |
|---|---|---|
| `transport` | byte carrier | `loopback`, `udp`, `tcp`, `unix`, `zmq` |
| `local_address` | local endpoint | required on the owner; optional on a ZMQ registering side |
| `peer_address` | peer endpoint | required on the registering side; optional where the transport can learn it |

They lock after `fmi2ExitInitializationMode`. Transport is runtime data; role and mode are build metadata (`CP-009`).

`loopback` takes no endpoint. `udp`/`tcp`/`unix` require `local_address`; `peer_address` is optional. For `zmq`, ownership is orthogonal to mode:

| Endpoint owner | Publisher uses | Subscriber uses |
|---|---|---|
| Publisher-hosted (standard) | `local_address` | `peer_address` |
| Subscriber-hosted (reverse) | `peer_address` | `local_address` |

The owner accepts registration; the other side registers. `fan-out` currently fixes publisher ownership and `fan-in` fixes subscriber ownership; generalized ownership is proposed. `adapter` owns both. A missing or empty `transport` for a non-`none` role, an unknown name, or an incompatible transport fails `fmi2ExitInitializationMode`; there is no loopback or environment fallback. Endpoints stay out of SSD/SSP; SSV supplies them.
