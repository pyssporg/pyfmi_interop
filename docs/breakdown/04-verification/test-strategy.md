---
id: TEST-001
type: test
title: Test strategy
summary: Seven pytest markers grade the fault class; the SysML-free suite covers the core and CLI, with generated sources, the CMake build, and the packed FMU as the artifacts under test.
date: 2026-11-20
status: current
---

# Test strategy

## Purpose

The maintainer choosing a level for a new check uses this node to know which fault class each marker owns; without it, a generated artifact is validated at the wrong level.

---

Tests are organized by artifact, not module; each level owns a fault class. `tests/core/` covers the SysML-free core, and
`tests/test_cli.py` plus `tests/conftest.py` cover the command surface.

| Marker | Fault class | Artifact under test |
|---|---|---|
| static | layering, the single wire contract, and rules that hold without execution | source tree |
| unit | one object's behaviour, no artifact written | IR validation |
| component | drift from a reviewed golden | generated source or FMI XML |
| contract | two directions disagreeing | IR round-trip and model ABI |
| system | end-to-end breakage | CLI and packaged `.fmu` |
| cpp | toolchain-dependent native breakage | native runtime and CMake |
| slow | long native runs, an orthogonal qualifier | the same artifacts |

Default gate: `python -m pytest -m "not slow"` plus `ctest` after the native
build, on Python 3.11 and 3.12; the full suite is `python -m pytest`; goldens
are compared, never regenerated.

Coverage: `tests/e2e/test_channel_matrix.py` still runs mode rows and reversed
ownership; those rows are transitional until `IMP-022` replaces them with role ×
ownership and multi-peer checks.
Native `test_fmi2_api.cpp` covers FIFO/fill/strict/addon;
`tests/test_intent_boundaries.py` carries the static marker; cross-process
determinism remains open (`IMP-019`).
