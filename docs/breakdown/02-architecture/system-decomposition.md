---
id: INFO-010
type: info
title: System decomposition
summary: One build path and one runtime interface over three planes, with transport as the only runtime seam; role, delivery, and serialization are baked at generation.
date: 2026-12-02
status: current
---

# System decomposition

## Purpose

The maintainer locating a change uses this node to see the three planes, the generated-model/runtime split, and the transport seam; without it, a change opens a second path.

---

`pyfmi_interop` has one build path and one runtime interface. The build turns IR JSON or a `ModelSpec` plus a `BuildConfig` into a generated native model and packages an FMI 2.0 CoSimulation FMU. The FMU is the only runtime interface; the build layer produces artifacts only.

The generated model owns the typed signals, accessors, the model hook, and the factory; its FMI 2.0 shell comes from the external FMI tooling, not the runtime library. The runtime owns `ModelRuntime`, the scheduler, the wire and payload codecs, `Channel`, and the transports; serialization backends are build-time emitters, not runtime components. They meet at `ModelRuntime`.

Data owns payload, format id, wire numbering (`CP-008`, `INFO-005`, `INFO-007`, `INFO-003`); channel owns role, direction, topic (`CP-009`, `INFO-006`); transport owns endpoints and byte movement (`CP-010`). Delivery is build-time in `Channel`, no seam (`CP-011`, `CP-012`, `INFO-009`).

Role, delivery, serialization bake at generation; transport is runtime-chosen from FMU parameters (`CP-010`). An adapter is both parts of one runtime (`INFO-006`). Failure follows the plane (`CP-014`); a second codec, facade, or role-specific path breaks it.
