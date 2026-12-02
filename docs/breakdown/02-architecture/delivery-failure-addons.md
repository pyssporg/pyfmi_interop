---
id: INFO-009
type: info
title: Delivery, failure, and addon behavior
summary: The single facade implements queue, fill, failure_strategy, and the queue_depth addon for sender, receiver, and adapter.
date: 2026-12-02
status: current
---

# Delivery, failure, and addon behavior

## Purpose

The maintainer changing delivery or diagnostics uses this node to see where queue, fill, failure policy, and the queue_depth addon live across roles; without it, the same policy appears to differ by role or artifact.

---

Queue, fill, failure policy, and the addon output are implemented once in `src/runtime/src/fmi2_cs_api.cpp` for a sender, a receiver, and an adapter; there is no adapter-specific delivery path. `BuildConfig.queue`, `.queue_capacity`, and `.fill` bake the receiver and gap policy (`CP-011`, `CP-012`):

| Queue | Each step | Full queue |
|---|---|---|
| `latest` (default) | newest frame replaces outputs | not applicable |
| `fifo-drop-oldest` | applies one oldest frame | drop oldest |
| `fifo-drop-newest` | applies one oldest frame | drop incoming |
| `fifo-error` | applies one oldest frame | fail `fmi2DoStep` |

A sender sends once per step and has no queue; with no new set-value call fill applies. A receiver with no frame also fills: `last-valid` holds, `null` writes NaN/0/false/empty, `start` uses the declared start, and `error` fails the step; `fmi2Get*` is valid after every step.

A queue receiver or adapter exposes `queue_depth`, an INTEGER discrete output and off-wire addon (`CP-013`); it is appended after the runtime parameters or reuses a declared output.

`failure_strategy` is the one runtime recovery parameter, fixed after initialization, default `best-effort` (`CP-015`). Endpoint setup, send failure, fill `error`, and `fifo-error` stay fatal under both values; peer unavailability, receive failure, and frame rejection follow the strategy (`CP-014`).
