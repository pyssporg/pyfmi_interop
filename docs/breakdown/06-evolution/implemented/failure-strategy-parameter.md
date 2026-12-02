---
id: IMP-014
type: imp
title: Add the failure_strategy parameter
summary: One fixed parameter selects best-effort or strict recovery per runtime error class, and fatal classes fail under both.
date: 2026-12-01
status: implemented
---

# Add the failure_strategy parameter

## Purpose

The integrator tuning runtime recovery uses this closed record to see the strategy parameter and its proven classes; without it, `CP-014` and `CP-015` describe recovery the artifact cannot select.

---

**Question:** does the runtime expose the `CP-014` classes through the `CP-015` strategy parameter?

Landed: `failure_strategy` is a parameter with default `best-effort`, capacity 16 (`src/pyfmi_interop/core/runtime_parameters.py:42`); the generator appends it when the interface does not declare it (`src/pyfmi_interop/core/codegen/cpp.py:83`), and packaging injects it so the description declares `parameter`/`fixed` while the wire and model id exclude it (`src/pyfmi_interop/core/packaging.py:94`).

- Evidence: `tests/core/test_product_contract.py:369` asserts one fixed parameter, absent from `wire.json`, with no model-id change.
- Evidence: `src/runtime/tests/test_fmi2_api.cpp:831` rejects an unknown value at initialization; `:1080` and `:1095` cover best-effort versus strict frame rejection; `:1112` covers peer unavailable; `:922` and `:1063` cover fatal fill and queue policy.
- Done when: met for the interop facade. Adapter artifacts still lack the parameter (`IMP-016`), and send failure is inferred from peer-unavailable rather than directly exercised (`TEST-007`).
