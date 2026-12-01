---
id: TEST-007
type: test
title: Failure handling and strategy matrix
summary: Verifies CP-014 failure classes and CP-015 best-effort and strict recovery.
date: 2026-12-01
status: current
---

# Failure handling and strategy matrix

## Purpose

The verifier diagnosing a failed build or run uses this leaf to run the `CP-014` and `CP-015` checks; without it, a recoverable deployment fault is treated as a rebuild.

---

Evidence status: partial. The interop facade covers initialization failure and both strategies; send failure is inferred from peer-unavailable, and the adapter still lacks the parameter, tracked by `IMP-016`.

1. Interface validation failure yields no artifact, so the stage is build, not runtime (`tests/core/test_codegen.py:339`, `tests/core/test_packaging.py:95`).
2. Endpoint setup is fatal: an unknown, empty, or wrong-transport endpoint fails `fmi2ExitInitializationMode` (`src/runtime/tests/test_fmi2_api.cpp:724`, `:748`, `:766`).
3. `failure_strategy` is one parameter, causality parameter and variability fixed, default `best-effort`, off the wire and out of the model id (`tests/core/test_product_contract.py:283`, `src/pyfmi_interop/core/runtime_parameters.py:21`).
4. An unknown value fails initialization (`src/runtime/tests/test_fmi2_api.cpp:831`).
5. Under `best-effort` a rejected frame holds previous values and a missing peer skips the send; under `strict` both fail the step (`src/runtime/tests/test_fmi2_api.cpp:1080`, `:1095`, `:1112`).
6. Fill `error` and queue `fifo-error` are fatal under both strategies (`src/runtime/tests/test_fmi2_api.cpp:922`, `:1063`).

The failure condition is a run whose error class, recovery, or exit is decided by a hard-coded branch that the parameter cannot select.
