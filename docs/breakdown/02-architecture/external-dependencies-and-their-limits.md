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

| Need | Supplies | Limit |
|---|---|---|
| FMI 2.0 C headers | `fmi2_headers()` supplies FMI ABI headers | not vendored; a bump changes the ABI |
| FMI 2.0 shell | `generate_c_runtime()` emits the CS shell; interop adds hooks | generated models skip the legacy facade |
| `modelDescription.xml` | `render_model_description()` emits a deterministic document | projection only |
| Reduction model | `Reduction` preserves identity and order | one-way; no XML re-derivation |
| C member spelling | `c.headers.member_expression()` matches header spelling | a local copy diverges |

Generated wire backends are `protobuf` (canonical) and `packed`; `opaque` is known but unsupported for a runtime wire role, and the native build's raw payload mode is not a generated backend. libprotobuf and libzmq are optional: without libprotobuf the native path uses the raw payload mode, without libzmq the transport is dropped (`CP-008`, `CP-010`).

The failure is a second source for generated artifacts: a vendored header, a hand-written shell instead of `generate_c_runtime()`, a local XML renderer, or respelled members (`TEST-009`).
