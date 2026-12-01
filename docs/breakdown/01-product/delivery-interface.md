---
id: CP-011
type: capability
title: Delivery interface
summary: Build-time fill and queue strategies decide what a sender sends and what a receiver exposes when no new message arrives.
date: 2026-12-01
status: current
---

# Delivery interface

## Purpose

The integrator choosing how frames are produced uses this node to know the sender and receiver strategies and why queue depth is documented but not yet exposed; without it, `fmi2DoStep` semantics differ per artifact.

---

Delivery is build-time behavior: what a sender offers each step, how a receiver treats incoming frames, and what happens on a gap.

`BuildConfig.queue` selects the receiver path:

| Strategy | Queue | Each `fmi2DoStep` | Full queue |
|---|---|---|---|
| `latest` (default) | none | newest frame replaces outputs | n/a |
| `fifo-drop-oldest` | bounded FIFO | applies one oldest frame | drop oldest |
| `fifo-drop-newest` | bounded FIFO | applies one oldest frame | drop incoming |
| `fifo-error` | bounded FIFO | applies one oldest frame | fail `fmi2DoStep` |

`BuildConfig.queue_capacity` bounds the FIFO. A sender has no queue and always sends once per `fmi2DoStep`; with no new set-value calls, fill applies. A receiver with no frame also applies fill (`CP-012`). `fmi2Get*` is valid after every `fmi2DoStep`.

The design gives queue receivers a synthetic off-wire INTEGER `queue_depth`; it is documented here but not yet in the interface definition or emitted. It is not a wire field.

No selector, FIFO, or fill choice exists yet; runtime behavior today is sender-sends-current plus receiver-holds-last.
