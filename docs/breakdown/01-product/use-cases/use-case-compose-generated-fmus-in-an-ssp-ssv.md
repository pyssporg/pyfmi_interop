---
id: CP-007
type: capability
title: Use case: compose generated FMUs in an SSP/SSV
summary: A system integrator composes generated sender and receiver FMUs without baking endpoints into the SSP, and supplies runtime values from the SSV.
date: 2026-12-02
status: current
---

# Use case: compose generated FMUs in an SSP/SSV

## Purpose

The system integrator assembling a portable composition uses this scenario to know that endpoints belong to deployment rather than the SSP; without it, every endpoint change forces a rebuild of the composition.

---

A system integrator asks: “Compose this sender and receiver in an SSP and set their endpoints at deployment, without rebuilding the composition.”

The product returns standard FMI 2.0 CoSimulation FMUs. Each exposes `transport`, `local_address`, `peer_address`, and `failure_strategy` as FMU parameters (`CP-010`, `CP-015`), so a composing tool can set them from an SSV while the SSP carries the interface alone. Endpoints stay out of the SSP, and the FMU's interface remains the declared variables (`CP-004`).

Success is observable: the packaged FMU declares a valid FMI 2.0 CS interface plus those deployment parameters, and no endpoint is baked into its model description or wire (`CP-010`).

Composition evidence is partial (`TEST-002`).

The use case strains at role: a two-way composition uses one adapter FMU, which carries both directions in one runtime, or two one-way FMUs (`CP-009`).
