---
id: INFO-009
type: info
title: Delivery, failure, and addon behavior
summary: One Channel implementation realizes queue, fill, failure_strategy, and addon outputs for sender, receiver, and adapter; the product nodes own the policies.
date: 2026-12-02
status: current
---

# Delivery, failure, and addon behavior

## Purpose

The maintainer changing delivery or diagnostics uses this node to see where queue, fill, failure policy, and the queue_depth addon live across roles; without it, the same policy appears to differ by role or artifact.

---

Queue, fill, and failure policy are realized once by `Channel`, not by the FMI facade. Addon outputs are written by a generated hook after output sync, reading `Channel`'s pending-frame state. The generated model drives `Channel` from `fmi2DoStep` and initialization. A sender, a receiver, and an adapter all use this one object; there is no adapter-specific delivery path.

The policies themselves are product promises, not architecture restatements: queue and step cadence (`CP-011`), gap fill (`CP-012`), addon outputs (`CP-013`), the runtime failure classification (`CP-014`), and the `failure_strategy` parameter (`CP-015`). This node owns only the mapping: one runtime object realizes them and every generated role binds to it.

The failure condition is a second implementation of any one policy, or a role that bypasses `Channel`.
