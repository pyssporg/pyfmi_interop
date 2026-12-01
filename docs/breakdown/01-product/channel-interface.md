---
id: CP-009
type: capability
title: Channel interface
summary: Causality derives the role, the build selects fan-out or fan-in, and the wire model id derives the topic.
date: 2026-12-01
status: current
---

# Channel interface

## Purpose

The integrator choosing who publishes or consumes uses this node to know how role, mode, and topic are selected; without it, a sender and receiver disagree on direction.

---

Channel is direction, role, mode, and topic identity, chosen at build time.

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
| `fan-out` (default) | one sender to several receivers | any transport |
| `fan-in` | several senders to one receiver | `zmq` only |

Mode is baked per artifact, not a runtime switch (`CP-010`). Receiver delivery (latest or FIFO) and gap fill are separate build choices (`CP-011`).

Topic identity, where the transport carries one, is derived from the wire model id, not authored. The model id hashes the INPUT/OUTPUT signals and their types, so changing the interface changes the topic; topic is not a `BuildConfig` field.
