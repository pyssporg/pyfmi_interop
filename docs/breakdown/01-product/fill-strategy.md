---
id: CP-012
type: capability
title: Fill strategy
summary: Build-time gap behavior for a sender with no new set calls or a receiver with no frame: last-valid, null, start, or error.
date: 2026-12-01
status: current
---

# Fill strategy

## Purpose

The integrator choosing gap behavior uses this node to know what values a sender sends or a receiver exposes when no new set call or frame arrives; without it, gaps silently reuse stale data.

---

Fill is a build-time choice (`BuildConfig.fill`) applied when a sender has no set-value calls since the previous step or a receiver has no frame to apply.

| Strategy | Real | Integer | Boolean | String |
|---|---|---|---|---|
| `last-valid` (default) | hold | hold | hold | hold |
| `null` | NaN | 0 | false | empty |
| `start` | declared start | declared start | declared start | declared start |
| `error` | fail `fmi2DoStep` | fail `fmi2DoStep` | fail `fmi2DoStep` | fail `fmi2DoStep` |

`last-valid` holds the last value from a set call or an applied frame; `start` uses the FMI start value; `error` fails the step instead of filling. Fill applies per signal and never becomes a wire field.

No fill selector exists yet; current behavior is `last-valid` (hold).
