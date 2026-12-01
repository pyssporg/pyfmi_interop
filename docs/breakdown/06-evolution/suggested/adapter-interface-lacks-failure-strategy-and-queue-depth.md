---
id: IMP-016
type: imp
title: Adapter interface lacks failure_strategy and queue_depth
summary: The adapter reduction emits transport parameters but not the runtime failure_strategy parameter or the queue_depth addon output.
date: 2026-12-01
status: suggested
---

# Adapter interface lacks failure_strategy and queue_depth

## Purpose

The integrator deploying an adapter uses this open candidate to see which new settings are FMI interface variables and which the adapter omits; without it, a runtime parameter and a build-time policy are confused.

---

**Question:** which of the new settings must appear in the FMI interface, and does the adapter declare them?

`failure_strategy` is an FMI `parameter` and `queue_depth` is an FMI `output`. The interop path synthesizes both (`src/pyfmi_interop/core/runtime_parameters.py:30`, `src/pyfmi_interop/core/packaging.py:322`). The adapter builds its `modelDescription.xml` from the `pyfmi_interfaces` reduction and its signals only from reduced variables (`src/pyfmi_interop/core/adapter.py:102`, `src/pyfmi_interop/core/adapter_model.py:208`), so neither variable reaches the adapter interface.

`queue`, `queue_capacity`, and `fill` are build-time behavior, not FMI variables; their adapter gap is `IMP-020`.

- Acceptance: an adapter FMU declares `failure_strategy` (`causality="parameter"`, `variability="fixed"`, default `best-effort`) and, for a queue receiver/adapter, `queue_depth` (INTEGER, discrete output, VR `0x40000000`); neither enters the wire or model id.
- Blocked by: the `pyfmi_interfaces` reduction/emitter must accept the two synthetic variables.
- Done when: adapter evidence appears under `TEST-006` and `TEST-007`.
