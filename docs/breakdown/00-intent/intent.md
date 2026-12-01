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

No value meaning crosses the artifact boundary; the artifacts carry an interface, not semantics.

- One interface yields the realtime model and an adapter carrying values along the wire, neither with equations or `user_step`.
- Causality sets direction: an `input` is published, an `output` is consumed, a `parameter` is never published; one message serves all inputs and outputs, with parameters off the wire.
- The `pyfmi_interfaces` model is consumed, not re-derived.
- An application loads a sender or receiver FMU and speaks the wire; no per-language client stays in parity, and Python is the build path and conformance oracle, not an endpoint.
- Data owns payload and field numbering, channel owns direction, bind, and topic, and transport owns endpoints and bytes; only serialization and transport are runtime-selected, channel mode is a build choice, and the framing is versioned.
- Deployment is the FMU parameter interface: transport settings come only from build-time metadata and parameters, the environment is never read, and a missing transport for a non-`none` role fails initialization, never loopback.
- SysML is composed outside in `pyfmi_sysml`, which reduces once; this repository declares no SysML extra, flag, or parser dependency.
- It never steps, schedules, judges, or translates; an interface in equals the same out.
- Non-goals: RPR, DIS, HLA/RTI, DCP, ED-247, ROS 2 vocabularies and translation; radio/medium models; time management; mission coordination; the federation-endpoint role; a protocol-adapter catalogue, each separate repository.
