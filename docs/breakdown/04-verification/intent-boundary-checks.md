---
id: TEST-009
type: test
title: Intent boundary checks
summary: Verifies the intent boundaries: no equations, no Python endpoint, no external ingestion, and no runtime environment fallback.
date: 2026-12-01
status: current
---

# Intent boundary checks

## Purpose

The maintainer judging a proposed change uses this leaf to run the intent's boundary checks; without it, scope drift and a second runtime endpoint pass as ordinary features.

---

Evidence status: covered by `tests/test_intent_boundaries.py` in the static marker; run `python -m pytest tests/test_intent_boundaries.py -q`.

1. No model equations or master algorithm appear in the interface, the wire, the generated model, or the adapter; behaviour lives only in the model hook. `test_adapter_renderer_contains_no_model_equations_or_user_step` and `test_generated_model_hook_is_the_only_equation_site` check the emitted layers.
2. The generated FMU is the only runtime interface, and the Python package exports the build contract only (`tests/core/test_wire.py:97`).
3. Interop imports no source dialect: no SysML package, ingestion extra, ingestion flag, or parser dependency. `test_interop_imports_no_source_dialect` and `test_cli_has_no_source_dialect_flags` check imports and flags.
4. None of the stated non-goals appears as a module or CLI surface; the static import and flag checks fail if one lands.
5. Runtime transport configuration comes from build metadata and the FMU parameter interface only; the process environment is never read (`test_runtime_never_reads_the_process_environment`; `tests/core/test_transport_config.py:45`).
6. Role and mode stay build choices, and parameters stay off the wire (`tests/core/test_product_contract.py:190`, `:283`, `:329`).

The failure condition is a change that widens the remit without a vision change, or a boundary with no test that can fail.
