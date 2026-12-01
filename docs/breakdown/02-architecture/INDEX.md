---
title: Architecture
summary: The layer map, the single IR, and the code generator that turns it into a realtime model.
---

# Architecture

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **INFO-002** [Layer and module map](layers.md) — A SysML-free core generates from an interface specification, C++ executes, and the generated model joins them through ModelRuntime and one IR; SysML composition lives in pyfmi_sysml.
- **INFO-003** [Specification and execution IR](ir.md) — ModelSpec is the public interface contract, BuildConfig the generation choices, and ModelDefinition the internal IR every generator reads.
- **INFO-004** [Code generation](codegen.md) — core/codegen emits a C++17 source tree and one CMakeLists.txt per model, with typed signals, publish/consume hooks, user_step, and the factory.
- **INFO-011** [Attribute semantics](attribute-semantics.md) — The composition layer extracts plain attribute values and interop owns every timing, type, identity and capacity decision.
- **INFO-012** [Data, channel, and transport planes](data-channel-and-transport-planes.md) — Serialization, channel mode, and byte transport are three planes with disjoint ownership and no cross-plane leaks.
<!-- pb:index:end -->
