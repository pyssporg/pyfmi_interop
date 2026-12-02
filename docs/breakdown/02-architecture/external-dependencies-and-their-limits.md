---
id: INFO-011
type: info
title: External dependencies and their limits
summary: The external components the product rests on, the architectural contract each supplies, and the limit each imposes.
date: 2026-12-02
status: current
---

# External dependencies and their limits

## Purpose

The maintainer proposing an external upgrade uses this node to see which component owns each contract and what a deployment may assume; without it, a vendored copy or fallback looks safe.

---

### `pyfmi-interfaces`

| Need | Provides | Why needed | Boundary |
|---|---|---|---|
| FMI 2.0 C headers | `fmi2_headers()` | runtime and model compile against the FMI ABI | not vendored; a missing install blocks the build; bumps change the ABI |
| FMI 2.0 shell | `generate_c_runtime()` | the CS facade is generated from the reduction; interop supplies only hooks | no second hand-written facade |
| `modelDescription.xml` | `render_model_description()` | the packaged FMU needs a deterministic, conformant document | interop only projects the model; generation time off |
| Reduction model | `Reduction`, `Component`, `Variable`, `ExportIdentity`, `Experiment` | one projection preserves references, identity, order | one-way; no FMI XML re-derivation |
| C member spelling | `c.headers.member_expression()` | generated names match header spelling and keyword escaping | use provider spelling; a local copy diverges |

C++17 and CMake are the native build path; distributions need built archives. libprotobuf/`protoc` and libzmq are optional: absence selects `raw` or removes `zmq`, fixed at build, and zmq-built FMUs need libzmq at load (`CP-008`, `CP-010`).

The failure is a second source: a vendored header, a hand-written shell, a local XML renderer, or respelled members (`TEST-009`).
