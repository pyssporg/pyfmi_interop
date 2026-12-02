---
id: CP-008
type: capability
title: Data interface
summary: The build selects protobuf or packed over the interface's INPUT/OUTPUT signals; opaque is unsupported, and parameters stay off the wire.
date: 2026-12-02
status: current
---

# Data interface

## Purpose

The maintainer changing the payload path uses this node to see the formats and what a peer must decode; without it, the wire bytes are guessed.

---

The build selects one backend, baked at generation; only `protobuf` and `packed` are supported, so changing format is a rebuild. An unknown name fails (`CP-014`).

| Backend | Status | How the interface becomes payload | Peer must decode with |
|---|---|---|---|
| `protobuf` | supported (default) | a tagged proto3 field per signal; the model ships the `.proto` | the shipped schema |
| `packed` | supported | signals concatenated in FMI value-reference order, with the per-type encodings in `INFO-005`, no tags or padding | the same layout and capacities |

`opaque` is a known backend that emits only `wire.json` and has no codec, so it is unsupported for a runtime wire role.

Packaged `wire.json` records each signal's `rate_hz` and the derived rate groups (name, period, deadline) as timing metadata. The scheduler is fixed-step, so a peer reads them as declarations, not a guarantee.

Data is the wire variable set, its field numbers, and the payload format. Wire fields are the `1..n` namespace of `INFO-003`; FMI value references are the other. Format tags are `INFO-007`; a peer must match or reject the frame (`CP-014`).
