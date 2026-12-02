---
id: INFO-010
type: info
title: System decomposition
summary: One build path and one runtime interface over three planes, with serialization and transport as the only runtime seams.
date: 2026-12-02
status: current
---

# System decomposition

## Purpose

The maintainer locating a structural change uses this node to see the three planes, the generated-model/runtime split, and the two runtime seams; without it, a change lands in the wrong module or opens a second path.

---

`pyfmi_interop` has one build path and one runtime interface. The Python path turns IR JSON or `ModelSpec` into one generated C++ model, builds it, and packages an FMI 2.0 CoSimulation FMU. The FMU is the only runtime interface; Python is not an endpoint. The generated model owns signals, accessors, hooks, and the factory; the runtime owns the scheduler, codec, delivery, FMI facade, and transports. They meet at `ModelRuntime`.

Data owns the payload, format id, and wire field numbering (`CP-008`, `INFO-005`, `INFO-007`, `INFO-003`). Channel owns role, direction, and topic (`CP-009`, `INFO-006`). Transport owns endpoints and byte movement (`CP-010`, `INFO-008`). Delivery is build-time behavior, not a fourth runtime seam (`CP-011`, `CP-012`, `INFO-009`). Only serialization and transport are runtime choices; role and delivery are baked in.

One FMI facade serves all roles; an adapter is the sender and receiver parts of one runtime (`INFO-006`). Failure follows the plane (`CP-014`). The failure condition is a second codec or facade, or a role with its own runtime path.
