---
id: IMP-012
type: imp
title: Add single channel mode
summary: single joins fan-out and fan-in as a build-time mode that a generated artifact carries into the codec and transport URI.
date: 2026-12-01
status: implemented
---

# Add single channel mode

## Purpose

The maintainer confirming the promised one-to-one mode exists uses this closed record to see the mode reach the artifact; without it, `CP-009` names a mode no build can select.

---

**Question:** can a build select a one-to-one channel instead of only the two fan modes?

Landed: `MODES` is `("single", "fan-out", "fan-in")` and `validate_mode` accepts all three (`src/pyfmi_interop/core/channel.py:12`); `BuildConfig` validates the value (`src/pyfmi_interop/core/spec.py:34`); the generator copies it into the model (`src/pyfmi_interop/core/codegen/cpp.py:72`). The runtime enum carries `Single` and the FMI facade maps it to the URI mode (`src/runtime/include/pyfmi_interop/runtime/model_runtime.hpp:82`, `src/runtime/src/fmi2_cs_api.cpp:214`).

- Evidence: `tests/core/test_product_contract.py:329` asserts the mode reaches `model.json`, the generated source, and the packaged URI examples.
- Evidence: `tests/e2e/test_channel_matrix.py:32` runs `single` in the sender/receiver matrix; `src/runtime/tests/test_transport.cpp:203` and `:529` cover URI parsing and the `zmq` arrangement; `src/runtime/tests/test_fmi2_api.cpp:854` covers a `single` step on loopback.
- Done when: met — a `single` build generates, packages, and interoperates; endpoint ownership is independent of mode (`IMP-017`).
