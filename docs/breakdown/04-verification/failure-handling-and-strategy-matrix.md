---
id: TEST-007
type: test
title: Failure handling and strategy matrix
summary: Verifies failure classes and best-effort and strict recovery in the single FMI facade.
date: 2026-12-02
status: current
---

# Failure handling and strategy matrix

## Purpose

The verifier diagnosing a failed build or run uses this leaf to run the failure-class and recovery checks; without it, a recoverable deployment fault is treated as a rebuild.

---

Evidence status: covered with one inference. `src/runtime/tests/test_fmi2_api.cpp` covers initialization failure, an unknown strategy value, frame rejection, peer unavailability, and both strategies; the test passes in `ctest`. Send failure is inferred from peer unavailability rather than forced independently. The parameter shape is pinned by `tests/core/test_product_contract.py`.

1. Interface validation failure yields no artifact, so the stage is build, not runtime (`CP-014`).
2. Endpoint setup is fatal: an unknown, empty, or wrong endpoint fails `fmi2ExitInitializationMode` (`INFO-008`).
3. `failure_strategy` is one parameter, causality parameter and variability fixed, default `best-effort`, off the wire and out of the model id (`CP-015`, `INFO-004`).
4. An unknown value fails initialization.
5. Under `best-effort` a rejected frame holds previous values and a missing peer skips the send; under `strict` both fail the step.
6. Fill `error` and queue `fifo-error` are fatal under both values (`CP-011`, `CP-012`).

The failure condition is a run whose class, recovery, or exit is decided by a hard-coded branch the parameter cannot select.
