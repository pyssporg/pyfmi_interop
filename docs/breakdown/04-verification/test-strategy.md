---
id: TEST-001
type: test
title: Test strategy
summary: Eight pytest markers grade the fault class; the SysML-free suite covers the core and CLI, with generated sources, the CMake build, and the packed FMU as the artifacts under test.
date: 2026-11-20
status: current
---

# Test strategy

## Purpose

The maintainer choosing a level for a new check uses this node to know which fault class each marker owns; without it, a generated artifact is validated at the wrong level.

---

Tests are organized by the artifact they can break, not by module; each level
owns a distinct fault class. `tests/core/` exercises the SysML-free core, and
`tests/test_cli.py` plus the shared `tests/conftest.py` cover the command
surface. SysML ingestion lives in `pyfmi_sysml`; this repository imports no
SysML package and carries no test dependency on `pyfmi-sysml`.

| Marker | Fault class | Artifact under test |
|---|---|---|
| static | layering, the single wire contract, and fixture or provenance rules that hold without execution | the package tree |
| unit | one object's behaviour, with no artifact written | the IR validation and timing rules |
| component | drift from a reviewed golden | a generated C++ source or FMI XML |
| contract | two directions disagreeing | the IR JSON round-trip and the generated model ABI against the runtime headers |
| system | end-to-end breakage | the CLI and the native build, from IR input to a packaged `.fmu` |
| cpp | a toolchain-dependent native breakage | the runtime and a generated model under C++17 and CMake |
| sysml | SysML ingestion, declared but unused here | reserved for suites that opt in |
| slow | long native runs, an orthogonal qualifier | the same system and cpp artifacts |

The `sysml` marker stays declared in `pyproject.toml`. Default gate:
`python -m pytest -m "not slow"` plus `ctest` after the native build, on
Python 3.11 and 3.12; the full suite is `python -m pytest`. The artifact
interop matrix (`TEST-002`) runs at system level in the default gate.
Goldens are compared, never regenerated in CI.
