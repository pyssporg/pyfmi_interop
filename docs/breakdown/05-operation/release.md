---
id: INFO-009
type: info
title: Release
summary: Tag after a green matrix, build the native runtime first, then build and guard the platform wheel and sdist.
date: 2026-11-09
status: current
---

# Release

## Purpose

The release manager cutting a platform wheel uses this node to follow the order from native build to publish and to know the tag and metadata checks; without it, a wheel ships missing archives or a mismatched tag.

---

A release is a platform wheel built after the native runtime, tagged only after
the test matrix is green:

native build -> wheel and sdist -> metadata guard -> tag guard -> publish

The version is single-sourced from `pyfmi_interop.__version__` and read by
setuptools through `dynamic = ["version"]`; the preconditions are a green `main`
on 3.11 and 3.12 and a clean checkout. The native build is
`cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` then
`cmake --build build`, and the artifacts come from
`python -m build --wheel --sdist` with wheel tag `py3-none-<platform>`. The
metadata guard requires exactly one wheel and one sdist, no `0.0.0`, and the
wheel contains `_runtime/libpyfmi_interop_runtime.a`,
`_runtime/libpyfmi_interop_transport.a`, the public headers under
`_runtime/include/`, and `_runtime/cmake/wire.cmake`. The tag guard requires a
`v<version>` tag equal to the imported `__version__`; publish uploads `dist/`
and attaches it to the GitHub release with `fail_on_unmatched_files: true`. The
current version lives in `pyfmi_interop.__version__` (`src/pyfmi_interop/__init__.py:42`),
with release history in `CHANGELOG.md`.
