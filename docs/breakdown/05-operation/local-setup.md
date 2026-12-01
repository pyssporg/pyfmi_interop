---
id: INFO-008
type: info
title: Local setup
summary: Build the native runtime with CMake, install the editable package in a venv, and install pyfmi_sysml and its siblings editable from their checkouts.
date: 2026-11-20
status: current
---

# Local setup

## Purpose

The contributor provisioning a workstation uses this node to install the native runtime and editable package in the right order; without it, the wheel or a generated model fails on missing archives.

---

Build the native runtime first, then install the Python package editable inside
a venv; the wheel build follows the same order.

1. Install Python >= 3.11, CMake, Ninja, and a C++17 compiler.
2. Configure the native build with `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`.
3. Build with `cmake --build build`, which produces `build/runtime/libpyfmi_interop_runtime.a`.
4. Run the native tests with `ctest --test-dir build --output-on-failure`.
5. Install the package: `python -m venv .venv`, `. .venv/bin/activate`, then `pip install -e ".[dev]"`.

An editable install succeeds without the native archives; a wheel build requires
them, and building or running a generated model needs them in `build/runtime/`
or under `pyfmi_interop/_runtime/`. `pip install -e ".[dev]"` installs
`pyfmi-interfaces`, the adapter FMI layer; there is no `[sysml]` extra. SysML
composition installs the sibling checkouts
editable with `pip install --no-deps -e ../pycps_sysml -e ../pyfmi_interfaces -e ../pyfmi_sysml`.
`python -m build` requires the runtime in `build/runtime/`; a source-only install
can opt out with `PYFMI_INTEROP_ALLOW_MISSING_RUNTIME=1`. The editable install
provides the `pyfmi-interop` CLI.
