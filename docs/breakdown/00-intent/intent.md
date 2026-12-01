---
id: INFO-001
type: info
title: Intent
summary: pyfmi_interop emits a realtime model, an adapter model, and an FMU from an interface specification, owning the data, channel, and transport planes but not SysML ingestion or model semantics.
date: 2026-12-01
status: current
---

# Intent

## Purpose

The contributor and integrator use this node to decide what the project commits to and refuses; without it, scope drift and missing boundaries pass as acceptable.

---

`pyfmi_interop` turns IR JSON or a `ModelSpec` into a realtime model, an adapter model, and an FMI 2.0 CoSimulation FMU, emitting sources, model description, and the FMU; no value meaning leaves the endpoint, with SysML ingestion in `pyfmi_sysml`.

- One interface yields the realtime model and an adapter carrying values along the wire, neither with equations or `user_step`.
- Causality sets direction: an `input` is published, an `output` is consumed, a `parameter` is never published; one message serves all inputs and outputs, with parameters off the wire and value references separate so a parameter never renumbers the wire.
- The `pyfmi_interfaces` model is consumed, not re-derived; each artifact owns one `fmi2*` facade, and they never share a binary.
- An application loads a sender or receiver FMU and speaks the wire; no per-language client stays in parity; Python is the build path and conformance oracle, not an endpoint.
- Data owns payload and field numbering, channel owns direction, bind, and topic, and transport owns endpoints and bytes; only serialization and transport are runtime-selected, channel mode is a build choice, and framing stays single-authority and versioned.
- Deployment is a parameter interface: transport settings come only from build-time metadata and parameters, never the environment; a missing transport for a non-`none` role fails initialization, never loopback; endpoints stay out of SSD/SSP and the SSV supplies values.
- SysML is composed outside: `pyfmi_sysml` reduces once and generates with `pyssp_sysml_definitions`; this repository declares no SysML extra, flag, or parser dependency.
- It never steps, schedules, judges, or translates; an interface in equals the same out.
- Non-goals: RPR, DIS, HLA/RTI, DCP, ED-247, ROS 2 vocabularies and translation; radio/medium models; time management; mission coordination; the federation-endpoint role; a protocol-adapter catalogue, each separate repository.

Artifact ships generators, protobuf schema and bindings, framing, and transport backends.
