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

Reduction -> `ModelSpec`: composition reduces SysML once.
`ModelSpec` -> generated C++ and adapter: the core emits both.
generated C++ and adapter -> packaged FMU: the runtime executes, packaging writes the archive.

| Component | Seam it owns | Must not own |
| --- | --- | --- |
| Core build path | It owns generation from `ModelSpec` through packaging. | SysML parsing, equations, runtime endpoint |
| Composition layer | It reduces SysML once to `ModelSpec` and calls the generator. | generation, wire renumbering, FMI emission |
| Interface model | It owns the FMI interface model and emitters that seed each facade. | equations, wire payload |
| Vocabulary | It carries `PysspCore` and artifact terms without Python dependencies. | parser, IR, policies |
| C++ runtime | It owns `ModelRuntime`, the scheduler, wire codec, `Transport` registry, and loopback. | per-backend payloads, FMI entry points |
| Transport backends | They own endpoint grammar and byte movement for UDP, TCP, Unix, and ZeroMQ. | payload format, topic meaning, channel mode |
| Generated model and adapter | The model owns typed signals, accessors, `user_step`, and the factory; the adapter owns wire flow and takes its facade from `pyfmi_interfaces`. | a shared binary, equations outside `user_step` |
