---
id: INFO-007
type: info
title: FMI facade
summary: Each artifact's FMI 2.0 facade maps fmi2 functions onto one ModelRuntime and contains no model equations; the core and the adapter never share a binary.
date: 2026-11-20
status: current
---

# FMI facade

## Purpose

The facade maintainer mapping FMI entry points onto one runtime needs to know which artifact owns which facade; without it, two binaries share a symbol and the ABI drifts.

---

Each artifact's FMI 2.0 facade maps `fmi2*` entry points onto one `ModelRuntime` instance and contains no model equations.

- **One facade per artifact:** the core emits the interop facade (checked-in `fmi2_cs_api.cpp` plus `packaging.render_model_description`), while the adapter takes its interface, headers, and model description from `pyfmi_interfaces`. Both export the same `fmi2*` ABI, so they never share a binary.
- **No declared step:** the adapter asks the emitter for `include_default_experiment=False`, so the emitted document has no `DefaultExperiment`.
- **Initialization:** transport opening at `fmi2ExitInitializationMode` and parameter handling are `CP-003`'s contract.
- **Step:** `fmi2DoStep` advances the runtime by the communication step on the caller's thread; it is synchronous and creates no background thread.
- **Scheduler:** the standalone scheduler is separate, and the synchronous facade does not drive it (`INFO-005`).
- **Lifecycle and errors:** instantiation calls `pyfmi_interop_create_model` and destruction calls its destroy function; initialization restores initial values and clears outputs, and errors become a status string, never a crash.
- **Boundary:** the facade knows FMI, the runtime knows the schedule, and the generated model knows the signals.
