---
id: CP-001
type: capability
title: Artifact contract
summary: A packaged model is a deterministic FMI 2.0 CoSimulation FMU carrying one generated realtime binary and the IR's variable set.
date: 2026-11-19
status: current
---

# Artifact contract

## Purpose

The integrator loading a packaged model uses this node to decide whether its bytes, variables, and layout can be trusted; without it, a non-deterministic or mis-numbered FMU ships unnoticed.

---

A packaged model is a valid FMI 2.0 CoSimulation FMU with deterministic bytes and one generated realtime binary.

- The archive holds `modelDescription.xml` at the zip root and the built shared library under `binaries/<platform>/`.
- The FMI `modelIdentifier` equals the generated model name and the binary stem in the archive.
- Every `ScalarVariable` has a unique name and a unique value reference taken from the IR (`INFO-003`); deployment parameters are emitted with `causality="parameter"`, `variability="fixed"`, and their authored `start` value.
- The wire model id hashes INPUT/OUTPUT signals only.
- Parameters never enter the wire: the descriptor, every payload codec, and the model id exclude them, and FMI value references and wire fields stay separate namespaces (`INFO-003`).
- Canonical `model.json` and `runtime.json` sit under `resources/`, with the backend's schema bundle beside the binary: `wire.json` for every backend and `<Model>.proto` for `protobuf` only, so the archive is self-describing (`core/packaging.py:134`).
- Packaging sorts entries, fixes modes and timestamps, and emits byte-identical archives for equal inputs (`core/packaging.py:140`, `core/packaging.py:244`).
- The document has one `CoSimulation` element and index-orders its outputs in `ModelStructure` before packaging (`core/packaging.py:268`, `core/packaging.py:311`).

- Done when: equal inputs produce byte-identical archives and an FMI validator accepts the document (`core/packaging.py:140`, `core/packaging.py:244`).
