---
id: TEST-009
type: test
title: Intent boundary checks
summary: Verifies no equations, no Python endpoint, no external ingestion, and no runtime environment fallback.
date: 2026-12-02
status: current
---

# Intent boundary checks

## Purpose

The maintainer judging a proposed change uses this leaf to run the intent's boundary checks; without it, scope drift and a second runtime endpoint pass as ordinary features.

---

Evidence status: covered. `tests/test_intent_boundaries.py` runs in the static marker and its nine cases pass locally.

1. No equations or master algorithm appear in the interface, wire, or generated model; behaviour lives only in the model hook (`test_generated_model_hook_is_the_only_equation_site`).
2. The generated FMU is the only runtime interface; Python exports the build contract only (`tests/core/test_wire.py`).
3. FMI header/XML tooling is the declared `pyfmi-interfaces` direct-URL artifact source and is used through `pyfmi_interfaces.model_description`; SysML ingestion remains outside (`test_fmi_artifact_source_is_declared_and_used`).
4. Interop imports no source dialect, ingestion extra, ingestion flag, or parser dependency (`test_interop_imports_no_source_dialect`, `test_cli_has_no_source_dialect_flags`).
5. None of the stated non-goals appears as a module or CLI surface.
6. Transport configuration comes only from build metadata and the FMU parameter interface; the process environment is never read (`test_runtime_never_reads_the_process_environment`, `INFO-008`).
7. Role is a build choice; peer count and topology are deployment, and parameters stay off the wire (`CP-009`, `CP-010`).

Failure is a remit widened without a vision change, or a boundary with no failing test.
