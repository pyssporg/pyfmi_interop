---
id: IMP-012
type: imp
title: Add single channel mode
summary: single was added as a build-time mode; the product now removes mode in favour of role and transport topology.
date: 2026-12-01
status: implemented
---

# Add single channel mode

## Purpose

The maintainer tracing the removed topology axis uses this closed record to see what `single` did before the mode removal; without it, the historical mode and the role-only contract are confused.

---

**Question:** can a build select a one-to-one channel instead of only the two fan modes?

Landed: `MODES` is `("single", "fan-out", "fan-in")` and `validate_mode` accepts all three (`src/pyfmi_interop/core/channel.py:12`); `BuildConfig` validates the value (`src/pyfmi_interop/core/spec.py:34`); the generator copies it into the model (`src/pyfmi_interop/core/codegen/cpp.py:72`). The runtime enum carries `Single` and the FMI facade maps it to the URI mode (`src/runtime/include/pyfmi_interop/runtime/model_runtime.hpp:82`, `src/runtime/src/fmi2_cs_api.cpp:214`).

- Evidence: `tests/core/test_product_contract.py:329` asserts the mode reaches `model.json`, the generated source, and the packaged URI examples.
- Evidence: `tests/e2e/test_channel_matrix.py:32` runs `single` in the sender/receiver matrix; `src/runtime/tests/test_transport.cpp:203` and `:529` cover URI parsing and the `zmq` arrangement; `src/runtime/tests/test_fmi2_api.cpp:854` covers a `single` step on loopback.
- Done when: met at the time — a `single` build generated, packaged, and interoperated; endpoint ownership was independent of mode (`IMP-017`). Superseded by `IMP-022`: `single` is no longer a product mode, and the current code still carries it until mode removal lands.
