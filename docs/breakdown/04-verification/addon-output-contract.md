---
id: TEST-006
type: test
title: Addon output contract
summary: Verifies addon outputs stay off the wire, reuse declared outputs, and otherwise take the next free value reference.
date: 2026-12-02
status: current
---

# Addon output contract

## Purpose

The verifier consuming FMU diagnostics uses this leaf to run the addon value-reference checks; without it, an addon output collides with an interface variable or leaks onto the wire.

---

Evidence status: covered on a receiver. `tests/core/test_product_contract.py` covers the declared-or-appended value reference and the queue-receiver-only rule, and `src/runtime/tests/test_fmi2_api.cpp` reads `queue_depth` after a FIFO step. The adapter shares the same facade path, but its `queue_depth` row is not separately exercised.

1. Addon outputs are FMI outputs, never wire fields, absent from `wire.json` and the payload, and never move the model id or topic (`CP-013`).
2. `queue_depth` is an INTEGER discrete output; if missing it is appended after the runtime parameters with the next free FMI value reference, and if declared it is reused (`INFO-009`).
3. A declared addon must be an output of the addon type; a mismatch or duplicate fails rather than producing an ambiguous variable.
4. `queue_depth` exists only for a queue receiver or adapter; a `latest` receiver and a sender have none (`CP-011`).
5. Packaging does not emit a duplicate declared addon, and the runtime finds it through the generated parameter and addon lookup (`INFO-004`).

The failure condition is an addon confused with an interface variable or colliding with a declared value reference.
