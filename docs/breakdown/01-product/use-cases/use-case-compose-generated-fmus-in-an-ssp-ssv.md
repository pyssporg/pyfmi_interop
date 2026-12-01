---
id: CP-007
type: capability
title: Use case: compose generated FMUs in an SSP/SSV
summary: A system integrator composes generated sender and receiver FMUs without baking endpoints into the SSP, and supplies runtime values from the SSV.
date: 2026-12-01
status: current
---

# Use case: compose generated FMUs in an SSP/SSV

## Purpose

The system integrator assembling a portable composition uses this scenario to know that endpoints belong to deployment rather than the SSP; without it, every endpoint change forces a rebuild of the composition.

---

A system integrator asks: “Compose this sender and receiver in an SSP and set their endpoints at deployment, without rebuilding the SSP.”

The actor gets portable composition: the generated FMUs are standard FMI 2.0 CoSimulation components, endpoints stay out of the SSD/SSP, and the SSV supplies the runtime transport values (`CP-010`).

Success is observable: the same SSP runs against a different SSV without rebuilding either FMU. The composition keeps the interface, not the deployment addresses.

The use case strains at role and mode: each generated artifact carries its role and channel mode, so a composition that needs both directions uses separate sender and receiver builds (`CP-009`, `CP-005`).
