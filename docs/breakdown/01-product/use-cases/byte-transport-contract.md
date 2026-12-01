---
id: CP-003
type: capability
title: Use case: deploy the same FMU at a different endpoint
summary: An integrator points a generated FMU at another peer by changing deployment values, without rebuilding the artifact.
date: 2026-11-24
status: current
---

# Use case: deploy the same FMU at a different endpoint

## Purpose

The integrator moving a generated FMU between networks uses this scenario to know which values are deployment data; without it, an endpoint change looks like a rebuild.

---

An integrator asks: “Point this FMU at a different peer without rebuilding it.”

The actor supplies the transport name and endpoint values through the FMU parameter interface (`CP-010`), reinitializes, and runs the same artifact. Success is observable: the FMU reaches the new peer while the interface and build stay unchanged.

The declared transports and both channel modes support this (`CP-010`, `CP-009`). Endpoints belong to deployment, so the SSP stays portable and the SSV supplies the values.

Only deployment values move; role and channel mode are baked into the artifact, and a different channel shape requires a rebuild (`CP-005`). A missing or unknown value fails initialization rather than falling back.
