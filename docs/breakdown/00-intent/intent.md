---
id: INFO-001
type: info
title: Intent
summary: From an interface specification, pyfmi_interop generates an FMI 2.0 CoSimulation model that sends, receives, or does both as an adapter on a pub/sub channel over a selected transport, without owning model semantics.
date: 2026-12-02
status: current
---

# Intent

## Purpose

The contributor and integrator use this node to decide what the project commits to and refuses; without it, scope drift and missing boundaries pass as acceptable.

---

Goal: from an interface specification, generate an FMI 2.0 CoSimulation model that sends, receives, or both on a pub/sub channel over a selected transport.

- The interface defines signals, not model semantics; equations stay in the model artifact, never in the interface or wire.
- Role derives from interface causality at generation; a build narrows it, never widens it. Peer count and topology are deployment properties; parameters stay off the wire.
- Serialization is a build-time choice baked into the codec; transport is the runtime choice from FMU parameters. A missing or empty transport is an error, never an environment fallback.
- The generated FMU is the only runtime interface; the build/conformance tooling is not an endpoint.
- FMI header and model-description XML tooling come from `pyfmi_interfaces`; SysML ingestion is composed outside this repository, and the input is IR JSON or `ModelSpec`, with no ingestion extra, flag, or parser dependency.

RPR, DIS, HLA/RTI, DCP, ED-247, ROS 2 vocabularies and translation, radio/medium models, time management, mission coordination, the federation-endpoint role, and protocol-adapter catalogues are non-goals, each a separate repository.
