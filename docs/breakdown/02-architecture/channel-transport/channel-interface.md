---
id: CP-009
type: capability
title: Channel interface
summary: Causality derives the role, the wire model id derives the topic, and the transport carries one or many peers.
date: 2026-12-02
status: current
---

# Channel interface

## Purpose

The maintainer changing role or topic derivation uses this node to see how causality selects direction and what fixes the topic; without it, a sender and receiver disagree on direction or namespace.

---

Channel owns direction, role, and topic identity; peer count and endpoints are deployment (`CP-010`), and delivery is separate (`CP-011`).

Role follows the interface's FMI causality, not authoring intent:

| Role | Causality | Included part | Wire behavior |
|---|---|---|---|
| `sender` | inputs only | sender | publishes inputs |
| `receiver` | outputs only | receiver | consumes outputs |
| `adapter` | inputs and outputs | sender and receiver | publishes inputs, consumes outputs |
| `none` | parameters only | none | no wire traffic |

A build override may narrow the derived role, never widen it: a receiver cannot become an adapter for an interface with no inputs.

Topic identity is the leading 8-byte model id of the wire frame, so a subscriber filters without parsing the payload (`INFO-007`). Any wire-interface change, including direction or rename, moves the id and therefore the topic; the digest formula and its parameter detail stay with `INFO-007`. Topic is not a build setting.
