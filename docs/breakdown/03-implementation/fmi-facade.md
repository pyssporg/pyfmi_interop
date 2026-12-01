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

- Now: the core emits the interop facade from checked-in `fmi2_cs_api.cpp` and `packaging.render_model_description` (`src/pyfmi_interop/core/packaging.py:252`), while the adapter takes its interface, headers, and model description from `pyfmi_interfaces` with `include_default_experiment=False` (`src/pyfmi_interop/core/adapter.py:108`); both export the same `fmi2*` ABI and never share a binary.
- Now: `fmi2DoStep` advances the runtime by the communication step on the caller's thread, synchronously and with no background thread (`src/runtime/src/fmi2_cs_api.cpp:31-32`, `:790-809`).
- Now: instantiation calls `pyfmi_interop_create_model`, destruction calls its destroy function, and reset restores initial values and clears outputs (`src/runtime/src/fmi2_cs_api.cpp:303`, `:314`, `:448`; `src/runtime/include/pyfmi_interop/runtime/model_runtime.hpp:113-115`).
- Blocked by: nothing open; a failure is logged and returned as `fmi2Error`, never a crash (`src/runtime/src/fmi2_cs_api.cpp:74-76`).
- Done when: the facade maps `fmi2*` onto one `ModelRuntime`, the adapter stays equation-free (`src/pyfmi_interop/core/adapter_render.py:728-729`), and the generated model keeps the signals (`src/pyfmi_interop/core/codegen/cpp.py:256-257`).
