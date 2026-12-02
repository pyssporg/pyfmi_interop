---
id: IMP-016
type: imp
title: Adapter interface lacks failure_strategy and queue_depth
summary: The adapter reduction does not append missing runtime parameters or the queue_depth addon output.
date: 2026-12-01
status: suggested
---

# Adapter interface lacks failure_strategy and queue_depth

## Purpose

The integrator deploying an adapter uses this open candidate to see which new settings are FMI interface variables and which the adapter omits; without it, a runtime parameter and a build-time policy are confused.

---

**Question:** which of the new settings must appear in the FMI interface, and does the adapter declare them?

`failure_strategy` and the transport parameters are FMI `parameter`s; `queue_depth` is an FMI `output`. The interop path adds each one only when the interface does not declare it (`src/pyfmi_interop/core/runtime_parameters.py:66`, `src/pyfmi_interop/core/addons.py:47`). The adapter builds its `modelDescription.xml` from the `pyfmi_interfaces` reduction and its signals only from reduced variables (`src/pyfmi_interop/core/adapter.py:102`, `src/pyfmi_interop/core/adapter_model.py:208`), so missing parameters and the addon never reach the adapter interface.

`queue`, `queue_capacity`, and `fill` are build-time behavior, not FMI variables; their adapter gap is `IMP-020`.

- Acceptance: an adapter FMU declares every missing runtime parameter (`causality="parameter"`, `variability="fixed"`, `failure_strategy` default `best-effort`) and, for a queue receiver/adapter, `queue_depth` (INTEGER, discrete output, next free VR); none enters the wire or model id.
- Blocked by: the `pyfmi_interfaces` reduction/emitter must accept the two synthetic variables.
- Done when: adapter evidence appears under `TEST-006` and `TEST-007`.
