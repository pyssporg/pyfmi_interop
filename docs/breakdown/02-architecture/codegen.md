---
id: INFO-004
type: info
title: Code generation
summary: core/codegen emits a C++17 source tree and one CMakeLists.txt per model, with typed signals, publish/consume hooks, user_step, and the factory.
date: 2026-11-20
status: current
---

# Code generation

## Purpose

The generator maintainer adding a C++ emission needs one file-role map; without it, a new hook edits the wrong template.

---

`core/codegen/` turns one `ModelSpec` or an internal `ModelDefinition` into a small C++17 project and one per-model `CMakeLists.txt`.

| File | Role |
| --- | --- |
| `core/codegen/__init__.py` | It exposes `generate_model(model, out_dir, config)`, where `config` is a `BuildConfig` or `None` and there is no `fmi_layer` argument. |
| `core/codegen/cpp.py` | It renders the sources, the hook, `model.json`, and the CMake file in the IR's canonical order. |
| `model_runtime.hpp` | It declares the typed signal members, value-reference accessors, runtime overrides, and codec hooks. |
| `model_runtime.cpp` | It implements signal descriptors, reset, the `step` that calls `user_step`, value access, and codec metadata. |
| `model_impl.hpp` | It holds the write-if-absent `user_step` hook and is the only editable build output. |
| `bindings.cpp` | It publishes FMI inputs outward and consumes FMI outputs inward, with parameters excluded from the frame. |
| `CMakeLists.txt` | It compiles the two translation units and links the static runtime, its public headers, and the selected transport. |
| `model.json` | It is the build manifest carrying the IR fingerprint. |

Equal IR and equal inputs produce byte-identical sources. The generator emits the interface and an empty hook; it does not synthesize equations or a solver, so change the IR or a template and regenerate.
