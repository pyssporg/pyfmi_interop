---
id: TEST-005
type: test
title: Delivery and fill matrix
summary: Verifies CP-011 queue strategies and CP-012 fill behavior across data types.
date: 2026-12-01
status: current
---

# Delivery and fill matrix

## Purpose

The verifier choosing a receiver policy uses this leaf to run the `CP-011` and `CP-012` checks; without it, a stale value or a dropped frame passes as correct delivery.

---

Evidence status: partial. Queue strategies and every fill strategy on a sender are exercised natively; a receiver is exercised for `null` and `start`, not separately for `last-valid` or `error`. Adapter build lacks queue/fill (`IMP-020`).

1. `BuildConfig.queue` selects `latest` (default), `fifo-drop-oldest`, `fifo-drop-newest`, or `fifo-error`, and `queue_capacity` bounds the FIFO (`tests/core/test_product_contract.py:50`, `:345`, `src/pyfmi_interop/core/delivery.py:20`).
2. A FIFO receiver applies one oldest frame per `fmi2DoStep`; a full queue drops oldest, drops newest, or fails the step as selected (`src/runtime/tests/test_fmi2_api.cpp:1020`, `:1042`, `:1063`).
3. `latest` drains and applies the newest frame (`src/runtime/tests/test_fmi2_api.cpp:999`).
4. A sender with no set-value call applies the selected fill per data type: `null`, `start`, `last-valid`, and `error` (`src/runtime/tests/test_fmi2_api.cpp:869`).
5. A receiver with no frame applies `null` or `start` (`src/runtime/tests/test_fmi2_api.cpp:933`); `fmi2Get*` is valid after every step, and fill never becomes a wire field.
6. A queue receiver exposes its pending depth through the addon output (`src/runtime/tests/test_fmi2_api.cpp:1011`, `:1033`, `:1054`).

The failure condition is a run that cannot name which frame or fill value each output held after a step.
