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

Build inputs bake into the artifact; runtime FMI variables are read at init.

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

**Runtime FMI variables — interop** (strings; `queue_depth` integer; locked)

| Variable | Origin | Values |
|---|---|---|
| `transport` | authored | `loopback`/`udp`/`tcp`/`unix`/`zmq`; required |
| `local_address` | authored | bind endpoint |
| `peer_address` | authored | connect endpoint |
| `failure_strategy` | synthetic | `best-effort` default; `strict` |
| `queue_depth` | synthetic | INTEGER; VR `0x40000000`; queue receiver/adapter |



**Interface membership**

Transport endpoints are authored, not synthesized. `failure_strategy` and `queue_depth` are synthesized by the interop path and omitted by the adapter (`IMP-016`). `queue`, `queue_capacity`, and `fill` are build-time, omitted by the adapter build API (`IMP-020`).
