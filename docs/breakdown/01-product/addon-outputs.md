---
id: CP-013
type: capability
title: Addon outputs
summary: Generated FMUs carry off-wire addon outputs with stable high value references from a fixed base.
date: 2026-12-01
status: current
---

# Addon outputs

## Purpose

The integrator consuming FMU diagnostics uses this node to know which off-wire outputs exist and why their value references are stable; without it, an addon output collides with an interface variable.

---

Addon outputs are generated FMI outputs that carry diagnostics rather than interface values. They are not wire fields, never enter `wire.json` or the payload (`CP-008`), and never move the model id or topic (`CP-009`).

| Addon | Value reference | Type | Variability | Meaning |
|---|---|---|---|---|
| `queue_depth` | `0x40000000` | INTEGER | discrete | frames pending after the step on a queue receiver (`CP-011`) |

More addons may follow; each is a separate FMI output. Value references come from the reserved static base `0x40000000` (1,073,741,824) and increment by one in append-only order: the next addon is `0x40000001`. They are never derived from declaration order and never reused.

The base clears `pyfmi_interfaces` zero-based interface references and the protobuf field-number ceiling (`0x1FFFFFFF`); the FMI `valueReference` is 32-bit, so the range remains valid. An addon value reference below the base, a reused reference, or an addon entering the wire or model id violates this contract (`CP-014`).
