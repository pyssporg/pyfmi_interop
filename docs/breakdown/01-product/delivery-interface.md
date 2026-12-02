---
id: CP-011
type: capability
title: Delivery interface
summary: Build-time queue strategy decides what a sender offers each step and what a receiver exposes when no new message arrives; gap fill belongs to `CP-012`.
date: 2026-12-02
status: current
---

# Delivery interface

## Purpose

The integrator choosing how frames are produced uses this node to know the sender and receiver strategies, queue behavior, and gap fill; without it, `fmi2DoStep` semantics differ per artifact.

---

Delivery is build-time: what a sender offers each step and how a receiver treats incoming frames.

`BuildConfig.queue` selects the receiver path:

| Strategy | Queue | Each `fmi2DoStep` | Full queue |
|---|---|---|---|
| `latest` (default) | none | newest frame replaces outputs | n/a |
| `fifo-drop-oldest` | bounded FIFO | applies one oldest frame | drop oldest |
| `fifo-drop-newest` | bounded FIFO | applies one oldest frame | drop incoming |
| `fifo-error` | bounded FIFO | applies one oldest frame | fail `fmi2DoStep` |

`BuildConfig.queue_capacity` bounds the FIFO. A sender has no queue and attempts one send per `fmi2DoStep`; its failure behavior is `CP-015`. With no new set-value calls, fill applies. A receiver with no frame also applies fill (`CP-012`). `fmi2Get*` is valid after every `fmi2DoStep`.

A queue receiver or adapter exposes its pending-frame depth as an addon output (`CP-013`); step-failure recovery is `CP-014`.
