---
id: INFO-001
type: info
title: Intent
summary: From an interface specification, pyfmi_interop generates an FMI 2.0 CoSimulation model that sends or receives the interface's values on a pub/sub channel over a selected transport, without owning model semantics.
date: 2026-12-01
status: current
---

# Intent

## Purpose

The contributor and integrator use this node to decide what the project commits to and refuses; without it, scope drift and missing boundaries pass as acceptable.

---

The goal: from an interface specification, generate an FMI 2.0 CoSimulation model that acts as a sender, receiver, or both on a pub/sub channel over a selected transport.

- The interface defines signals, not model semantics; equations stay in the model artifact, never in the interface or wire.
- Role and channel mode are build choices: an `input` is published, an `output` is consumed, and parameters stay off the wire.
- Serialization and transport are runtime choices from build metadata and FMU parameters; the environment is never read, and a missing transport for a non-`none` role fails initialization.
- The generated FMU is the only runtime interface; Python is the build path and conformance oracle, not an endpoint.
- Source-dialect ingestion is composed outside this repository; the input here is IR JSON or `ModelSpec`, with no ingestion extra, flag, or parser dependency.
- Non-goals: RPR, DIS, HLA/RTI, DCP, ED-247, ROS 2 vocabularies and translation; radio/medium models; time management; mission coordination; the federation-endpoint role; a protocol-adapter catalogue, each a separate repository.
