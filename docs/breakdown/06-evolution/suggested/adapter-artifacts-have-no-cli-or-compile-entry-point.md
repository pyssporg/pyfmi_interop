---
id: IMP-011
type: imp
title: Adapter artifacts have no CLI or compile entry point
summary: CP-004 names the CLI and compile_model as the build surface, but both emit only the interop facade.
date: 2026-12-01
status: suggested
---

# Adapter artifacts have no CLI or compile entry point

## Purpose

The integrator building both artifacts uses this open candidate to see that only one facade has a documented entry point; without it, the adapter stays Python-only by accident.

---

**Question:** can the documented build surface produce the adapter artifact as well as the interop model?

No. `CP-004` names the `pyfmi-interop` CLI or `compile_model` as the build surface and requires one facade per artifact. The CLI `generate` calls `generate_model`, which emits the interop facade (`src/pyfmi_interop/cli.py:134`), and `compile_model` also calls `generate_model` (`src/pyfmi_interop/core/pipeline.py:40`). The adapter path is `write_adapter_tree` (`src/pyfmi_interop/core/adapter.py:75`), reachable only from Python with a reduction; no CLI verb or compile entry packages an adapter tree.

- Acceptance: one documented command or function per artifact yields an FMU with the right `modelDescription.xml`, or `CP-004` scopes the build surface to the interop facade and names the adapter owner.
- Blocked by: whether the adapter receives its own documented entry or stays a composition-layer call.
- Done when: a reader can build either artifact without reading a private module.
