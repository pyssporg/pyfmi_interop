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

Transport is byte movement: it carries whole frames and does not interpret the interface.

The runtime parameters are Strings declared by the interface; the generator does not inject them.

| Parameter | Selects | Values / meaning |
|---|---|---|
| `transport` | byte carrier | `loopback`, `udp`, `tcp`, `unix`, `zmq` |
| `bind_address` | local endpoint | scheme-specific address |
| `peer_address` | remote endpoint | scheme-specific address; optional where the transport can learn it |

They are writable in the instantiated state and Initialization Mode, then locked after `fmi2ExitInitializationMode`. The transport name is runtime data, while role and mode are build metadata (`CP-009`).

| Carrier | Frames | Endpoint |
|---|---|---|
| `loopback` | single-process | no bind or peer |
| `udp` | datagrams | bind, optional peer |
| `tcp` | stream | bind, optional peer |
| `unix` | local datagrams | bind, optional peer |
| `zmq` | topic-prefixed multipart | bind and peer; required for `fan-in` |

A missing or empty `transport` for a non-`none` role, an unknown name, or a transport that cannot carry the mode fails `fmi2ExitInitializationMode`; there is no loopback or environment fallback. Endpoints stay out of SSD/SSP, and the SSV supplies runtime values.
