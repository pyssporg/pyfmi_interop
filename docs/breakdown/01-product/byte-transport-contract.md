---
id: CP-003
type: capability
title: Byte transport contract
summary: The repository defines the wire frame and one Transport interface; the loopback backend is always built, and no protocol binding ships.
date: 2026-11-24
status: current
---

# Byte transport contract

## Purpose

The implementor wiring a model to a peer uses this node to decide which transport setting comes from where and when a bad value fails; without it, deployment drifts to environment defaults or silent loopback.

---

A transport carries wire frames; it does not interpret the model interface.

- The repository owns the envelope and the `Transport` interface, not a protocol; there is no adapter catalogue or compile-gated protocol stub.
- The runtime interface is the generated FMU (`CP-004`), and there is no Python runtime client.
- Frames are exchanged as whole non-owning byte spans, and a backend allocates its queues or buffers in `initialize()`, never in `send` or `receive`.
- `loopback`, `udp`, `tcp`, `unix`, and `zmq` name the byte carriers; the CLI lists the same names and the registry is authoritative at run time, while framing is the only contract this repository defines for them.
- The in-process loopback backend is always built and is the only backend needed for single-process tests.
- Deployment is a parameter interface: transport configuration comes only from build-time metadata (role, mode, serialization, model-id topic, generated parameter lookup) and the model's `parameter` interface (`transport`, `bind_address`, `peer_address`), resolved when initialization mode is exited.
- The process environment is never read, and a missing or empty `transport` value for a non-`none` role is an error at `fmi2ExitInitializationMode`, never a loopback default.
- Endpoints stay out of SSD/SSP, and the SSV parameter set supplies runtime values.
- The parameter interface is configuration, not state: FMI `causality="parameter"`, `variability="fixed"`, writable in the instantiated state and in Initialization Mode, locked after `fmi2ExitInitializationMode`, and never a wire field; runtime behaviour belongs in `in` ports, not parameters.
- An unknown transport name or parameter value is reported and makes initialization fail, with no silent fallback to loopback or another backend.

- Now: `resolve_transport_uri` builds the URI from the `transport`, `bind_address`, and `peer_address` parameters (`src/runtime/src/fmi2_cs_api.cpp:111`).
- Now: `fmi2ExitInitializationMode` opens the transport after the master exits initialization and reports a missing URI as an error (`src/runtime/src/fmi2_cs_api.cpp:392`).
- Blocked by: nothing open; the resolver rejects an empty scheme with the accepted-value list (`src/runtime/src/fmi2_cs_api.cpp:120`).
- Done when: a missing or unknown transport makes initialization fail instead of falling back to loopback (`src/runtime/src/fmi2_cs_api.cpp:408`).
