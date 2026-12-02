---
id: CP-005
type: capability
title: Use case: generate a sender, receiver, or adapter FMU
summary: An integrator turns one interface specification into an FMU that publishes its inputs, consumes its outputs, or both.
date: 2026-12-02
status: current
---

# Use case: generate a sender, receiver, or adapter FMU

## Purpose

The integrator starting from an interface specification uses this scenario to know what the build returns and when a role choice needs a rebuild; without it, the actor expects a runtime role switch that does not exist.

---

An integrator asks: “Turn this interface into an FMU that sends its inputs, receives its outputs, or does both.”

The actor supplies an interface specification. Causality determines the role: inputs only derive `sender`, outputs only derive `receiver`, both derive `adapter`, and parameters only derive `none` (`CP-009`). A build-time role override may narrow that result, never widen it, so an interface with no inputs cannot become an adapter. The build returns a packaged FMU whose declared variables match the interface and whose direction follows the resolved role (`INFO-001`, `CP-009`).

Success is observable: the FMU loads in an FMI 2.0 host and exposes the specified interface. An adapter is one FMU that publishes inputs and consumes outputs in the same runtime, not a second artifact (`CP-009`).

The use case strains when the actor wants to change role at run time: a different role is a rebuild (`CP-009`). Peer count and endpoints are deployment, not rebuilds (`CP-010`). Equations stay outside the interface specification (`INFO-001`).
