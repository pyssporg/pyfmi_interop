---
id: CP-005
type: capability
title: Use case: generate a sender or receiver FMU
summary: An integrator turns one interface specification into an FMU that publishes its inputs or consumes its outputs.
date: 2026-12-01
status: current
---

# Use case: generate a sender or receiver FMU

## Purpose

The integrator starting from an interface specification uses this scenario to know what the build returns and when a role choice needs a rebuild; without it, the actor expects a runtime role switch that does not exist.

---

An integrator asks: “Turn this interface into an FMU that sends its inputs or receives its outputs.”

The actor supplies an interface specification and chooses the channel shape. The product returns a packaged FMU whose declared variables match the interface and whose direction follows causality (`INFO-001`, `CP-009`).

The actor can check success by loading the FMU in an FMI 2.0 host and seeing the same interface it specified. One interface can be built as sender, receiver, or both, and fan-out and fan-in are build choices (`CP-009`).

The use case strains when the actor wants to change role or channel mode at run time: both are baked at build, so a different channel shape is a rebuild. Equations are outside the promise; the interface defines signals, not model behavior.
