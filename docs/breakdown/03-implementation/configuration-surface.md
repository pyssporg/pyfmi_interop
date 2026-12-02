---
id: INFO-004
type: info
title: Configuration surface
summary: The build-time and runtime settings the code exposes, and which of them are FMI interface variables.
date: 2026-12-02
status: current
---

# Configuration surface

## Purpose

The integrator choosing a build or deployment value uses this leaf to see every setting the code actually exposes and where it is consumed; without it, a build field, an FMI parameter, and a baked fact look interchangeable.

---

One build path takes IR JSON or a `ModelSpec` plus `BuildConfig` and emits one generated C++17 model. A separate adapter artifact is gone: `role=adapter` composes the sender and receiver parts (`INFO-006`). Each generated model compiles the FMI 2.0 shell from `pyfmi_interfaces.generate_c_runtime` plus interop's hook adapter; the old `src/runtime/src/fmi2_cs_api.cpp` facade remains only in the shared convenience target and is not part of a generated artifact.

| Surface | Fields |
|---|---|
| `ModelSpec` | `name`; `signals`; `step_size_s`; `realtime=True`; `interface`; `description`; `metadata`; `rate_groups`; `guid=uuid5(name)` |
| `Signal` | `name`; `data_type` (`INFO-005`); `direction`; `rate_hz`; `unit`; `initial`; `capacity`; wire `value_reference`; FMI `fmi_value_reference` |

`BuildConfig` has exactly the fields below; it has no channel-mode field and no name prefix.

| Field | Default | Alternatives |
|---|---|---|
| `serialization` | `protobuf` | `packed`; `opaque` descriptor-only |
| `role` | derived from causality | `sender`/`receiver`/`adapter`/`none`; an override narrows only (`CP-009`) |
| `queue` | `latest` | `fifo-drop-oldest`/`fifo-drop-newest`/`fifo-error` |
| `queue_capacity` | `16` | `>=1` for a FIFO |
| `fill` | `last-valid` | `null`/`start`/`error` |

The CLI exposes `--serialization`, `--role`, `--queue`, `--queue-capacity`, and `--fill`; there is no channel-mode flag.

Every artifact exposes the same four runtime FMI parameters, `causality="parameter"` and `variability="fixed"`, reused when the interface declares them and appended otherwise (`CP-010`, `CP-015`):

| Parameter | Type | Meaning |
|---|---|---|
| `transport` | String | carrier; required for a non-`none` role |
| `local_address` | String | bind endpoint |
| `peer_address` | String | connect endpoint |
| `failure_strategy` | String | `best-effort` default; `strict` |

`queue_depth` is a declared-or-appended addon output, never a parameter (`CP-013`).
