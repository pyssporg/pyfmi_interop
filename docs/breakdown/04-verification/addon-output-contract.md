---
id: TEST-006
type: test
title: Addon output contract
summary: Verifies CP-013 addon outputs stay off the wire and use stable high value references.
date: 2026-12-01
status: current
---

# Addon output contract

## Purpose

The verifier consuming FMU diagnostics uses this leaf to run the `CP-013` value-reference checks; without it, an addon output collides with an interface variable or leaks onto the wire.

---

Evidence status: partial. The interop facade is covered on the packed FMI description and in native stepping; an adapter built through `pyfmi_interfaces` still receives neither the addon output (`IMP-016`) nor a queue (`IMP-020`).

1. Addon outputs are FMI outputs, never wire fields, absent from `wire.json` and the payload, and never move the model id or topic (`tests/core/test_product_contract.py:242`).
2. `queue_depth` is an INTEGER, discrete addon at value reference `0x40000000` (`tests/core/test_product_contract.py:237`, `:242`, `src/pyfmi_interop/core/addons.py:41`).
3. Addon value references start at the reserved base and increment append-only; they never follow declaration order and are never reused (`src/pyfmi_interop/core/addons.py:49`, `:55`).
4. The base clears the zero-based interface references and protobuf field ceiling, and fits the 32-bit FMI field (`src/pyfmi_interop/core/addons.py:28`).
5. A reused reference or a wire/model-id leak fails import or packaging (`src/pyfmi_interop/core/addons.py:55`, `tests/core/test_product_contract.py:242`).
6. On a queue receiver, `queue_depth` reflects the frames pending after the step (`src/runtime/tests/test_fmi2_api.cpp:1033`, `:1054`).

The failure condition is a generated FMU whose diagnostic output can be confused with an interface variable or whose value reference shifts when a signal is added.
