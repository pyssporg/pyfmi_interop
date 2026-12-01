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

- The repository owns the envelope and `Transport` interface, not a protocol, and ships no adapter catalogue or protocol stub.
- Frames are non-owning byte spans; a backend allocates queues or buffers in `initialize()`, never in `send` or `receive`.
- `loopback`, `udp`, `tcp`, `unix`, and `zmq` are the byte carriers, framing is their only contract, and `loopback` always builds for single-process tests.
- The parameter interface is configuration, not state: writable in the instantiated state and Initialization Mode, locked after `fmi2ExitInitializationMode`, never a wire field; runtime behaviour belongs in `in` ports.

Deployment is the FMU parameter interface.

| Source | Resolved from | Failure |
|---|---|---|
| Build-time metadata | role, mode, serialization, model-id topic, generated parameter lookup (`src/runtime/src/fmi2_cs_api.cpp:111`) | unknown or unavailable value fails initialization |
| FMU parameters | `transport`, `bind_address`, `peer_address` at `fmi2ExitInitializationMode` (`src/runtime/src/fmi2_cs_api.cpp:392`) | missing or empty `transport` for a non-`none` role fails initialization, never loopback (`src/runtime/src/fmi2_cs_api.cpp:408`) |
| Process environment | never read (`src/runtime/src/fmi2_cs_api.cpp:111`) | no environment default |
| SSD/SSP and SSV | endpoints stay out of SSD/SSP; SSV supplies runtime values | unknown name or value fails with no fallback (`src/runtime/src/fmi2_cs_api.cpp:120`) |

- Done when: missing or unknown transport fails initialization instead of falling back to loopback (`src/runtime/src/fmi2_cs_api.cpp:408`).
