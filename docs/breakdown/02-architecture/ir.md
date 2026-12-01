---
id: INFO-003
type: info
title: Specification and execution IR
summary: ModelSpec is the public interface contract, BuildConfig the generation choices, and ModelDefinition the internal IR every generator reads.
date: 2026-11-20
status: current
---

# Specification and execution IR

## Purpose

The generator and adapter writer deciding which number identifies a signal need one owner for both value namespaces; without it, a parameter shift renumbers the wire.

---

`ModelSpec` is the public contract a caller hands to the generator; `ModelDefinition` is the internal IR every generator, builder, and packager reads.

| Aspect | Rule |
| --- | --- |
| Public contract | `ModelSpec` in `core/spec.py` carries the interface, and `BuildConfig` carries `serialization`, `role`, `mode`, and `prefix`. |
| Internal IR | `ModelDefinition`, `Signal`, and `RateGroup` live in `core/ir.py`; `ModelSpec.to_model(config)` projects onto it. |
| FMI value references | They are the `pyfmi_interfaces` namespace: 0-based, declaration order, parameters included, never renumbered. |
| Wire fields | They are `1..n` over INPUT/OUTPUT only in canonical name order, parameters excluded (`src/pyfmi_interop/core/adapter.py:16-31`). |
| Timing | A realtime model stores `step_size_s`, and every signal rate and group is an integer multiple of the step. |
| Types | Real, integer, boolean, and string; a string signal carries a fixed `capacity` so storage is preallocated. |
| Identity | The GUID is a uuid5 of the model name; an adapter publishes the `pyfmi_interfaces` export GUID and its wire model reuses it. |
| Serialization | Canonical JSON round-trips through `model_to_dict` and `model_from_dict`; `model.json` is the internal build manifest. |
| Refusals | Duplicate names, duplicate value references, and misaligned rates raise before generation. |
