---
id: TEST-001
type: test
title: Test strategy
summary: Seven pytest markers grade the fault class; generated sources, the native build, and the packed FMU are the artifacts under test.
date: 2026-12-02
status: current
---

# Test strategy

## Purpose

The maintainer choosing a level for a new check uses this node to know which fault class each marker owns; without it, a generated artifact is validated at the wrong level.

---

Tests are organized by artifact, not module. `tests/core/` covers the SysML-free core, `tests/test_cli.py` and `tests/test_intent_boundaries.py` cover the command and static surfaces, and `src/runtime/tests/` plus `tests/e2e/test_channel_matrix.py` cover the native runtime and the multi-FMU exchange.

| Marker | Fault class | Artifact |
|---|---|---|
| static | layering, one wire contract, boundaries | source tree |
| unit | one object's behaviour, no artifact | IR and configuration |
| component | drift from a reviewed golden | generated source or FMI XML |
| contract | two directions disagreeing | IR round-trip and model ABI |
| system | end-to-end breakage | CLI and packaged `.fmu` |
| cpp | toolchain-dependent native breakage | native runtime and CMake |
| slow | long native runs, orthogonal | the same artifacts |

The default gate is `python -m pytest -m "not slow"` plus `ctest` after the native build; the full suite is `python -m pytest`, and goldens are compared, never regenerated.

Evidence status: covered. The default `pytest -m "not slow"` gate passes, `ctest` passes the runtime, FMI API, wire, and transport tests (including TCP stream reassembly), and the ZMQ sender/receiver and sender/adapter/receiver matrix passes in both endpoint-ownership arrangements.
