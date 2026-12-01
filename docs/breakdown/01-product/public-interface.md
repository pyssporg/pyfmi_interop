---
id: CP-004
type: capability
title: Public interface
summary: A caller supplies IR JSON or a ModelSpec plus BuildConfig and receives a valid deterministic FMI 2.0 CoSimulation FMU; the FMU is the only runtime interface.
date: 2026-12-01
status: current
---

# Public interface

## Purpose

The integrator deciding what to depend on uses this node to see the promised build input, FMU output, deployment parameters, and wire; without it, a caller binds to an internal build path instead.

---

An integrator builds from an interface specification and depends on one runtime surface: the generated FMI 2.0 CoSimulation FMU and its deployment parameters (`CP-010`).

The build surface is the `pyfmi-interop` CLI or `compile_model(spec, out_dir, config=...)`. A caller supplies IR JSON or a `ModelSpec` plus a `BuildConfig` that selects serialization, role, channel mode, and delivery. The result is a valid, deterministic FMU (`INFO-001`).

The public interfaces are:

| Interface | Selected by | Meaning |
|---|---|---|
| Data (`CP-008`) | `BuildConfig.serialization` | payload format and wire field numbering |
| Channel (`CP-009`) | causality for role, `BuildConfig.mode` | direction, role, mode, and topic |
| Transport (`CP-010`) | runtime `transport`, `local_address`, `peer_address` | byte movement and endpoints |
| Delivery (`CP-011`) | `BuildConfig.queue`, `.queue_capacity`, `.fill` | sender cadence, receiver latest/FIFO, and gap fill (`CP-012`) |
| Addon outputs (`CP-013`) | fixed high value references | off-wire FMU outputs with stable value references |
| Failure strategy (`CP-015`) | runtime `failure_strategy` | `best-effort` default or `strict` recovery |

Failure classes are `CP-014`; strategy is `CP-015`.

Python is the build and conformance path, not an endpoint (`INFO-001`). A second documented runtime interface would reopen the boundary this closes.
