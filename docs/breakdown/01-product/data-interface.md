---
id: CP-008
type: capability
title: Data interface
summary: The build selects protobuf or packed over the interface's INPUT/OUTPUT signals; opaque is unsupported, and parameters stay off the wire.
date: 2026-12-01
status: current
---

# Data interface

## Purpose

The integrator choosing a payload uses this node to know which formats exist and what a peer must decode; without it, the bytes on the wire are guessed.

---

Data is the interface's value set, wire field numbers, and the build-time payload format.

The variable set is INPUT/OUTPUT signals only, numbered `1..n` in canonical name order; parameters stay off the wire, and FMI value references stay a separate namespace (`INFO-003`).

`BuildConfig.serialization` selects one backend; only `protobuf` and `packed` are supported:

| Backend | Status | Format id | How the interface becomes payload | Peer must decode with |
|---|---|---|---|---|
| `protobuf` | supported | 1 | each signal is a tagged proto3 field; the model ships the `.proto` | the shipped schema |
| `packed` | supported | 2 | signals concatenated in value-reference order, no tags or padding: real `float64`, integer `int32`, boolean `uint8`, string `uint32`+UTF-8; arrays flattened | the same layout and string capacities |
| `opaque` | unsupported | 0 | no mapping; emits only `wire.json`, no codec | the caller's agreement; unsupported |

An unknown name fails, with no fallback. The format id travels in the frame, so a peer must use the same schema or layout. Changing format is a rebuild, not a runtime choice. Format `0` remains the raw-byte tag but has no supported generated backend.
