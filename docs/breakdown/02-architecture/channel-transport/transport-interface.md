---
id: CP-010
type: capability
title: Transport interface
summary: The runtime transport and endpoint parameters select byte movement, peer count, and ownership; missing or unknown values fail initialization.
date: 2026-12-02
status: current
---

# Transport interface

## Purpose

The maintainer changing endpoint ownership uses this node to see which parameter binds or connects, where transport is selected, and when initialization fails; without it, a bad deployment looks like a silent loopback.

---

Transport moves bytes, not interface meaning. Selection uses build metadata (role, model id/topic) and FMU parameters; serialization selects the payload codec (`CP-008`), not the transport. The environment is never read.

| Parameter | Selects | Meaning |
|---|---|---|
| `transport` | byte carrier | a registered name; the set and availability are `INFO-008` |
| `local_address` | bind endpoint | the local socket binds here |
| `peer_address` | connect endpoint | the local socket connects here |

No default transport: absent or empty `transport` for a non-`none` role fails `fmi2ExitInitializationMode` instead of falling back to `loopback`. `failure_strategy` is recovery policy (`CP-015`).

`local_address` binds and `peer_address` connects; `udp`, `tcp`, and `unix` require `local_address` (`unix` takes an absolute path or `@name`); a ZMQ one-way role takes exactly one address and an adapter both. ZMQ is single-frame PUB/SUB: the SUB filter is the frame's leading 8-byte model id (`CP-009`), with no multipart topic frame, XSUB/XPUB, or monitor path. Parameters lock after `fmi2ExitInitializationMode`; a missing endpoint, unknown/unavailable name, or unsupported peer arrangement fails initialization (`CP-014`). Endpoints stay out of SSD/SSP; the SSV supplies them (`CP-003`, `CP-007`).
