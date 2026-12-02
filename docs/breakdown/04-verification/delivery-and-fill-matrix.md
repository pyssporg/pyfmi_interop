---
id: TEST-005
type: test
title: Delivery and fill matrix
summary: Verifies queue strategies, per-type fill, and queue_depth for sender, receiver, and adapter in the single FMI facade.
date: 2026-12-02
status: current
---

# Delivery and fill matrix

## Purpose

The verifier choosing a receiver policy uses this leaf to run the queue and fill checks; without it, a stale value or a dropped frame passes as correct delivery.

---

Evidence status: covered for sender and receiver. `src/runtime/tests/test_fmi2_api.cpp` exercises `latest`, the three FIFO paths, all four fills on a sender, `null` and `start` on a receiver, `queue_depth`, and both failure strategies; the test passes in `ctest`. The Python build path is pinned by `tests/core/test_product_contract.py`. The adapter runs the same facade (`INFO-009`); its latest-wins exchange is covered by `tests/e2e/test_channel_matrix.py`, but a queued or gap-filled adapter row is not separately exercised.

1. `BuildConfig.queue` selects `latest` (default), `fifo-drop-oldest`, `fifo-drop-newest`, or `fifo-error`, and `queue_capacity` bounds the FIFO (`CP-011`).
2. A FIFO receiver applies one oldest frame per `fmi2DoStep`; a full queue drops oldest, drops newest, or fails the step (`INFO-009`).
3. `latest` drains and applies the newest frame.
4. Fill applies per type on a sender with no set-value call and on a receiver with no frame: `last-valid`, `null`, `start`, `error` (`CP-012`).
5. The same facade serves sender, receiver, and adapter; there is no adapter-only delivery path (`INFO-006`).
6. A queue receiver exposes its pending depth after the step (`CP-013`, `TEST-006`).

The failure condition is a run that cannot name which frame or fill value each output held after a step.
