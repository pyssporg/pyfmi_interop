---
id: CP-004
type: capability
title: Public interface
summary: A caller supplies IR JSON or a ModelSpec plus BuildConfig and receives a valid deterministic FMI 2.0 CoSimulation FMU; its fixed parameters are the only runtime surface.
date: 2026-12-01
status: current
---

# Public interface

## Purpose

The integrator deciding what to depend on uses this node to see the whole promised surface — build input, FMU output, deployment parameters, and wire — without binding to a client library.

---

An integrator builds from an interface specification and depends on one runtime surface: the generated FMI 2.0 CoSimulation FMU and its fixed parameters (`CP-010`).

The build surface is the `pyfmi-interop` CLI or `compile_model(spec, out_dir, config=...)`. A caller supplies IR JSON or a `ModelSpec` — name, signals, step size, rate groups, metadata, and GUID — plus a `BuildConfig` that selects serialization, role, and channel mode. The result is a valid, deterministic FMU (`CP-001`).

The public interfaces are:

| Interface | Selected by | Meaning |
|---|---|---|
| Data (`CP-008`) | `BuildConfig.serialization` | payload format and wire field numbering |
| Channel (`CP-009`) | causality for role, `BuildConfig.mode` | direction, role, mode, and topic |
| Transport (`CP-010`) | runtime `transport`, `local_address`, `peer_address` | byte movement and endpoints |
| Delivery (`CP-011`) | `BuildConfig.queue`, `.queue_capacity`, `.fill` | sender send cadence, receiver latest/FIFO, and gap fill (`CP-012`) |

Python is the build path and conformance oracle, not an endpoint. The failure condition is a second documented runtime interface: any per-language client kept in parity reopens the problem this boundary closes.
