---
id: CP-013
type: capability
title: Addon outputs
summary: Generated FMUs carry off-wire addon outputs; each reuses a declared output or takes the next free value reference.
date: 2026-12-01
status: current
---

# Addon outputs

## Purpose

The integrator consuming FMU diagnostics uses this node to know which off-wire outputs exist and how their value references are chosen; without it, an addon output collides with an interface variable.

---

Addon outputs are generated FMI outputs that carry diagnostics rather than interface values. They are not wire fields, never enter `wire.json` or the payload (`CP-008`), and never move the model id or topic (`CP-009`).

| Addon | Type | Variability | Meaning |
|---|---|---|---|
| `queue_depth` | INTEGER | discrete | frames pending after the step on a queue receiver (`CP-011`) |

When the interface already declares an output with the addon name, that output is reused and the addon is not appended again. Otherwise the addon is appended after the runtime parameters and takes the next free FMI value reference, following the same declaration-order rule as interface variables. More addons may follow in the same append-only order.

A declared addon must be an output of the addon's type. A mismatched declaration, a duplicate output, or an addon entering the wire or model id violates this contract (`CP-014`).
