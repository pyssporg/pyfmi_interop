---
id: CP-004
type: capability
title: Public interface
summary: A caller supplies IR JSON or a ModelSpec plus BuildConfig and receives a valid deterministic FMI 2.0 CoSimulation FMU; the FMU is the only runtime interface.
date: 2026-12-02
status: current
---

# Public interface

## Purpose

The integrator deciding what to depend on uses this node to see the promised build input, FMU output, deployment parameters, and wire; without it, a caller binds to an internal build path instead.

---

An integrator builds from an interface specification and depends on one runtime surface: the generated FMI 2.0 CoSimulation FMU and its deployment parameters (`CP-010`).

The build surface is the `pyfmi-interop` CLI or `compile_model(spec, out_dir, config=...)`: IR JSON or a `ModelSpec` plus a `BuildConfig` that selects serialization, role, and delivery. The result is a valid, deterministic FMU (`INFO-001`).

The public interfaces are:

| Surface | Contract owner | Chosen by |
|---|---|---|
| Data | `CP-008` | `BuildConfig.serialization` |
| Channel (role) | `CP-009` | `BuildConfig.role`, derived from causality when unset |
| Transport | `CP-010` | runtime `transport`, `local_address`, `peer_address` |
| Delivery | `CP-011` | `BuildConfig.queue`, `.queue_capacity` |
| Fill | `CP-012` | `BuildConfig.fill` |
| Addon outputs | `CP-013` | declared output or appended |
| Failure strategy | `CP-015` | runtime `failure_strategy` |

Every row defers its contract to the owner; failure classes are `CP-014`. A second runtime endpoint would reopen the boundary the project closes (`INFO-001`).
