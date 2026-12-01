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

Direction follows causality: an `input` is published, an `output` is consumed, and a `parameter` stays off the wire. The derived role is `sender` (inputs only), `receiver` (outputs only), `adapter` (both), or `none` (neither); a caller may narrow the role, never widen it (`INFO-001`).

`BuildConfig.mode` selects `fan-out` (default: one sender reaches several receivers) or `fan-in` (several senders converge on one receiver). Mode is baked per artifact, not a runtime switch; fan-in requires `zmq` (`CP-010`).

Topic identity, where the transport carries one, is derived from the wire model id, not authored. The model id hashes the INPUT/OUTPUT signals and their types, so changing the interface changes the topic; topic is not a `BuildConfig` field.
