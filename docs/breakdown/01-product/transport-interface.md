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

The runtime parameter `transport` selects `loopback`, `udp`, `tcp`, `unix`, or `zmq`. `bind_address` and `peer_address` supply endpoints; loopback takes neither. All three are String `parameter` signals declared by the interface; the generator does not inject them. They are writable in the instantiated state and Initialization Mode, then locked after `fmi2ExitInitializationMode`. The transport name is runtime data, while role and mode are build metadata (`CP-009`).

The byte carriers use a `scheme://bind` address with an optional peer; ZeroMQ also carries the role, mode, and topic selected at build (`CP-009`).

A missing or empty `transport` for a non-`none` role, an unknown name, or a transport that cannot carry the mode fails `fmi2ExitInitializationMode`; there is no loopback or environment fallback. Endpoints stay out of SSD/SSP, and the SSV supplies runtime values.
