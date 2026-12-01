---
id: CP-006
type: capability
title: Use case: run a generated FMU against a peer
summary: An integrator deploys a generated FMU, supplies transport and endpoints through its parameters, and exchanges the declared values with a peer.
date: 2026-12-01
status: current
---

# Use case: run a generated FMU against a peer

## Purpose

The integrator deploying a generated FMU uses this scenario to know what must be supplied before stepping and how a bad deployment surfaces; without it, a missing endpoint looks like a silent loopback success.

---

An integrator asks: “Connect this FMU to my peer over the chosen transport and exchange the declared values each step.”

The actor instantiates the FMU, supplies the transport name and endpoint values through the FMU parameter interface (`CP-010`), exits initialization, and steps the model. A sender publishes its inputs, a receiver consumes its outputs, and an adapter does both (`CP-009`).

Success is observable: the peer receives the declared values, and the FMU reports no transport error.

The use case strains at the peer: a mismatched artifact shows as a rejected frame (`CP-009`, `CP-014`).
