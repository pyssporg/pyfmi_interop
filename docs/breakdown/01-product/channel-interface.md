---
id: CP-009
type: capability
title: Channel interface
summary: Causality derives the role, the wire model id derives the topic, and the transport carries one or many peers.
date: 2026-12-01
status: current
---

# Channel interface

## Purpose

The integrator choosing who publishes or consumes uses this node to know how role and topic are selected and why peer count is not a rebuild; without it, a sender and receiver disagree on direction.

---

Channel is direction, role, and topic identity. Role is chosen at build time; peer count and endpoints are deployment. Direction follows causality, and the derived role is:

| Role | Causality | Included part | Wire behavior |
|---|---|---|---|
| `sender` | inputs only | sender | publishes inputs |
| `receiver` | outputs only | receiver | consumes outputs |
| `adapter` | inputs and outputs | sender and receiver | publishes inputs, consumes outputs |
| `none` | parameters only | none | no wire traffic |

`adapter` composes those two parts; it is not a third channel implementation.
`BuildConfig.role` may narrow the derived role, never widen it.
Transport owns topology, ownership, and endpoints (`CP-010`); delivery is separate (`CP-011`). Topic identity comes from the wire model id, not authoring. The id hashes the model name and each wire signal's name, direction, value reference, and data type, parameters excluded, so any wire-interface change, including direction or rename, moves the topic. Topic is not a `BuildConfig` field.
