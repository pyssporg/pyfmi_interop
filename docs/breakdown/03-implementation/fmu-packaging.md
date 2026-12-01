---
id: INFO-015
type: info
title: FMU packaging
summary: packaging.py writes the deterministic FMI 2.0 archive and its self-describing resources from the generated model.
date: 2026-12-01
status: current
---

# FMU packaging

## Purpose

The packaging maintainer changing the archive layout uses this node to know which entries and fixed metadata produce a deterministic FMU; without it, zip order or timestamps drift and equal inputs diverge.

---

`packaging.py` turns the generated model and its built library into one deterministic FMI 2.0 CoSimulation archive.

- Now: the archive holds `modelDescription.xml` at the root, the shared library under `binaries/<platform>/`, and `model.json`, `runtime.json`, and `transport.json` under `resources/`; the selected backend's schema sits beside the binary (`src/pyfmi_interop/core/packaging.py:104-128`).
- Now: the FMI `modelIdentifier` equals the model name and the binary stem.
- Now: entries are sorted, modes and timestamps are fixed, and equal model and build inputs produce byte-identical archives (`src/pyfmi_interop/core/packaging.py:140-142`).
- Now: the document has one `CoSimulation` element and index-orders outputs in `ModelStructure` before packaging (`src/pyfmi_interop/core/packaging.py:268`, `:311`).
- Done when: equal inputs produce byte-identical archives and an FMI validator accepts the document.
