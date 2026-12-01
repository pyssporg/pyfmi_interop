---
id: INFO-002
type: info
title: Layer and module map
summary: A SysML-free core generates from an interface specification, C++ executes, and the generated model joins them through ModelRuntime and one IR; SysML composition lives in pyfmi_sysml.
date: 2026-11-22
status: current
---

# Layer and module map

## Purpose

The generator and reviewer deciding which layer owns a change need one component-and-seam map, so no filename becomes a seam; without it, a new backend or payload format edits three layers.

---

Composition reduces SysML once, the core emits IR-backed C++ and the adapter, the native runtime executes the schedule, and the generated model supplies signals and `user_step`.

| Component | Seam it owns | Must not own |
| --- | --- | --- |
| Core build path | It turns IR or `ModelSpec` into C++ sources, wire schema, adapter, and a packaged FMU. | It must not parse SysML, hold equations, or become a runtime endpoint. |
| Composition layer | It reduces SysML once to `ModelSpec` and calls the generator. | It must not generate, renumber wire fields, or emit FMI. |
| Interface model | It owns the FMI interface model and emitters that seed each facade. | It must not hold equations or the wire payload. |
| Vocabulary | It carries `PysspCore` and artifact terms without Python dependencies. | It must not hold the parser, IR, or policies. |
| C++ runtime | It owns `ModelRuntime`, the scheduler, wire codec, `Transport` registry, and loopback. | It must not own per-backend payloads or FMI entry points. |
| Transport backends | They own endpoint grammar and byte movement for UDP, TCP, Unix, and ZeroMQ. | They must not own payload format, topic meaning, or channel mode. |
| Generated model and adapter | The model owns typed signals, accessors, `user_step`, and the factory, and the adapter owns wire flow and takes its facade from `pyfmi_interfaces`. | They must not share a binary or put equations outside `user_step`. |
