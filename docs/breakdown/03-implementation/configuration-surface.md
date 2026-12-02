---
id: INFO-004
type: info
title: Configuration surface
summary: The build-time, generated, and runtime settings available on each artifact, and which are FMI interface variables.
date: 2026-12-01
status: current
---

# Configuration surface

## Purpose

The integrator choosing a build or deployment value uses this leaf to see every setting the code actually exposes and where it is consumed; without it, a build field, an FMI parameter, and a baked fact look interchangeable.

---

Build inputs bake; runtime FMI variables are read at init.

**Authored interface**

| Surface | Fields |
|---|---|
| `ModelSpec` | `name`; `signals`; `step_size_s`; `realtime=True`; `interface`; `description`; `metadata`; `rate_groups`; `guid=uuid5(name)` |
| `Signal` | `name`; `data_type` (`INFO-005`); `direction`; `rate_hz=base`; `unit`; `initial`; `capacity`; `value_reference` (wire); `fmi_value_reference` (declaration) |

**Build configuration** (`str`; `queue_capacity` int)

| Field | Default | Alternatives |
|---|---|---|
| `serialization` | `protobuf` | `packed`; `opaque` descriptor-only |
| `role` | derived | `sender`/`receiver`/`adapter`/`none` |
| `prefix` | `None` | adapter naming |
| `mode` | `fan-out` | `single`; `fan-in` (ZMQ) |
| `queue` | `latest` | `fifo-drop-oldest`/`-newest`/`fifo-error` |
| `queue_capacity` | `16` | `>=1` for FIFO |
| `fill` | `last-valid` | `null`/`start`/`error` |
| CLI / adapter | `--serialization --role --mode --queue --queue-capacity --fill` | adapter: `component serialization role prefix mode` |

**Runtime FMI parameters — interop** (parameter/fixed, locked)

| Parameter | VR | Type | Variability | Meaning |
|---|---|---|---|
| `transport` | declared/next | String | fixed | carrier; `loopback`/`udp`/`tcp`/`unix`/`zmq`; required |
| `local_address` | declared/next | String | fixed | bind endpoint |
| `peer_address` | declared/next | String | fixed | connect endpoint |
| `failure_strategy` | declared/next | String | fixed | `best-effort` default; `strict` |

Reused if declared; otherwise appended after interface signals.

`queue_depth` is a declared-or-appended addon output (`CP-013`).

**Interface membership**

All five are synthesized only when missing; the adapter omits them (`IMP-016`). Adapter build lacks queue/fill (`IMP-020`).
