---
id: IMP-013
type: imp
title: Add delivery and fill strategies
summary: BuildConfig selects four queue strategies and four fill strategies, and the generated artifact applies them per step.
date: 2026-12-01
status: implemented
---

# Add delivery and fill strategies

## Purpose

The integrator relying on queue or fill behavior uses this closed record to see where the choice is built and proven; without it, `CP-011` and `CP-012` name policy the artifact cannot select.

---

**Question:** can a build select the queue and fill behavior `CP-011` and `CP-012` define?

Landed: `BuildConfig` carries `queue`, `queue_capacity`, and `fill` with validated defaults (`src/pyfmi_interop/core/spec.py:34`); the strategy names and enum mapping live in `src/pyfmi_interop/core/delivery.py:20`; the generator copies the choice into the model and emits the selected enum and capacity into the runtime (`src/pyfmi_interop/core/codegen/cpp.py:72`, `:313`). A queue receiver also gets the `queue_depth` addon (`src/pyfmi_interop/core/addons.py:69`).

- Evidence: `tests/core/test_product_contract.py:50` covers defaults and validation, `:345` the generated descriptors, and `:384` deterministic generation with delivery.
- Evidence: `src/runtime/tests/test_fmi2_api.cpp:999` covers latest, `:1020` drop-oldest, `:1042` drop-newest, `:1063` fifo-error, `:869` sender fill, and `:933` receiver fill.
- Done when: met for the interop facade. Adapter artifacts still lack the queue and fill build path (`IMP-020`), and receiver `last-valid`/`error` are not separately exercised (`TEST-005`).
