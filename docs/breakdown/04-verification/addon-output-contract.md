---
id: TEST-006
type: test
title: Addon output contract
summary: Verifies CP-013 addon outputs stay off the wire, reuse declared outputs, and otherwise take the next free value reference.
date: 2026-12-01
status: current
---

# Addon output contract

## Purpose

The verifier consuming FMU diagnostics uses this leaf to run the `CP-013` value-reference checks; without it, an addon output collides with an interface variable or leaks onto the wire.

---

Evidence status: partial. The interop facade is covered on the packed FMI description and in native stepping; the adapter still receives neither the addon output (`IMP-016`) nor a queue (`IMP-020`).

1. Addon outputs are FMI outputs, never wire fields, absent from `wire.json` and the payload, and never move the model id or topic (`tests/core/test_product_contract.py:321`).
2. `queue_depth` is an INTEGER, discrete output. If missing, it is appended after the runtime parameters with the next free FMI value reference; if declared, the declared output is reused (`src/pyfmi_interop/core/addons.py:47`, `tests/core/test_product_contract.py:292`).
3. Packaging skips a declared addon instead of emitting a duplicate, and the runtime discovers the addon value reference through `addon_value_reference` (`src/pyfmi_interop/core/packaging.py:346`, `src/pyfmi_interop/core/codegen/cpp.py:488`).
4. A declared addon must be an output of the addon type; a mismatch or duplicate fails rather than producing an ambiguous variable (`src/pyfmi_interop/core/addons.py:70`).
5. On a queue receiver, `queue_depth` reflects the frames pending after the step (`src/runtime/tests/test_fmi2_api.cpp:1046`, `:1067`).

The failure condition is an addon confused with an interface variable or colliding with a declared value reference.
