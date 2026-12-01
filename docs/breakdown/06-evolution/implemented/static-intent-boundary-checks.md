---
id: IMP-018
type: imp
title: Static intent boundary checks
summary: The static marker now carries a source-and-generated-tree check for equations, ingestion, runtime environment, and endpoint drift.
date: 2026-12-01
status: implemented
---

# Static intent boundary checks

## Purpose

The maintainer judging a proposed change uses this record to see which intent boundaries now fail without execution; without it, scope drift passes because no test can reject it.

---

**Question:** does any test reject a change that crosses an intent boundary before it runs?

Yes. `tests/test_intent_boundaries.py` carries `pytest.mark.static` and checks four boundaries: interop imports no `pyfmi_sysml`/`pycps_sysml` package, the CLI exposes no source-dialect flags, the runtime and transports never call `getenv`, and the adapter renderer contains no `user_step` or generated-model equation body. The generated hook remains the single equation site (`src/pyfmi_interop/core/codegen/cpp.py`).

- Acceptance: the test fails when a SysML dependency or flag appears, the environment is read in runtime/transport code, or an equation site leaks into the adapter.
- Done when: `TEST-009` moves from partial to covered and the test runs in the default gate.
- Evidence: `python -m pytest tests/test_intent_boundaries.py -q` and the full default gate `python -m pytest -m "not slow"`.
