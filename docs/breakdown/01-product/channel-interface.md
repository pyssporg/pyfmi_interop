---
id: CP-009
type: capability
title: Channel interface
summary: Causality derives the role, the build selects the topology, and the wire model id derives the topic.
date: 2026-12-01
status: current
---

# Channel interface

## Purpose

The integrator choosing who publishes or consumes uses this node to know how role, mode, and topic are selected; without it, a sender and receiver disagree on direction.

---

Channel is direction, role, topology, and topic identity, chosen at build time.

Direction follows causality, and the derived role is:

| Role | Causality | Wire behavior |
|---|---|---|
| `sender` | inputs only | publishes inputs |
| `receiver` | outputs only | consumes outputs |
| `adapter` | inputs and outputs | publishes inputs, consumes outputs |
| `none` | parameters only | no wire traffic |

`BuildConfig.role` may narrow the derived role, never widen it (`INFO-001`). `BuildConfig.mode` selects the topology:

| Mode | Topology | Constraint |
|---|---|---|
| `single` | one-to-one | any transport |
| `fan-out` (default) | one-to-many | any transport |
| `fan-in` | many-to-one | `zmq` only |

Only `fan-out` and `fan-in` are implemented; `single` is proposed. Endpoint ownership is orthogonal: either publisher or subscriber may own the local endpoint for any mode (`CP-010`). Today `fan-out` fixes publisher ownership and `fan-in` fixes subscriber ownership. Mode is baked per artifact; delivery is separate (`CP-011`).

Topic identity, where the transport carries one, is derived from the wire model id, not authored. The model id hashes the INPUT/OUTPUT signals and their types, so changing the interface changes the topic; topic is not a `BuildConfig` field.
