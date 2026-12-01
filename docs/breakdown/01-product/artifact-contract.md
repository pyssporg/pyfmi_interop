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
- The GUID is the stable uuid5 derived from the model name (`INFO-003`), and the wire model id hashes INPUT/OUTPUT signals only.
- Parameters are configuration, never payload fields, so the descriptor, the three payload codecs (`protobuf`, `packed`, `opaque`), and the model id exclude them. FMI value references are the `pyfmi_interfaces` namespace — zero-based, declaration order, parameters included; wire field numbers are `1..n` over INPUT/OUTPUT signals only, in canonical name order, parameters excluded.
- Canonical `model.json` and `runtime.json` sit under `resources/`, with the selected backend's schema bundle next to the binary: `wire.json` for every backend and `<Model>.proto` for `protobuf` only, so the archive is self-describing.
- Packaging sorts entries, fixes file modes and timestamps to a constant, and emits byte-identical archives for equal inputs.
- The document has one `CoSimulation` element and declares its outputs index-ordered in `ModelStructure` before the archive is written.

- Now: packaging sorts names and fixes the mode and timestamp through `_zip_info` (`core/packaging.py:140`, `core/packaging.py:244`).
- Now: `render_model_description` emits one `CoSimulation` and an index-ordered `ModelStructure` (`core/packaging.py:268`, `core/packaging.py:311`).
- Blocked by: nothing open, since the packager writes a self-describing archive in one pass (`core/packaging.py:134`).
- Done when: equal inputs produce byte-identical archives and an FMI validator accepts the document (`core/packaging.py:140`, `core/packaging.py:244`).
