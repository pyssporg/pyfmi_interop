---
id: CP-008
type: capability
title: Data interface
summary: The build selects one payload format over the interface's INPUT/OUTPUT signals; parameters stay off the wire.
date: 2026-12-01
status: current
---

# Data interface

## Purpose

The integrator choosing a payload uses this node to know which formats exist and what a peer must decode; without it, the bytes on the wire are guessed.

---

Data is the interface's value set, its wire field numbers, and the payload format selected at build time.

The variable set is INPUT/OUTPUT signals only, numbered `1..n` in canonical name order; parameters stay off the wire, and FMI value references remain a separate namespace (`INFO-003`).

`BuildConfig.serialization` selects `protobuf` (format id 1, schema-driven proto3 with a shipped `.proto`), `packed` (format id 2, deterministic tagless layout), or `opaque` (format id 0, caller bytes passed through). An unknown name fails; there is no fallback.

The selected format id travels in the frame, and a peer must decode with the same schema or layout. Changing the format is a rebuild, not a runtime choice.
