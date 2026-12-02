---
id: CP-015
type: capability
title: Failure strategy
summary: One runtime failure_strategy parameter selects best-effort or strict behavior per runtime error class.
date: 2026-12-02
status: current
---

# Failure strategy

## Purpose

The integrator tuning runtime recovery uses this node to choose how recoverable errors are handled and what remains fatal; without it, a best-effort run hides a lossy peer.

---

`failure_strategy` is one of four runtime FMI parameters; the other three are `transport`, `local_address`, and `peer_address` (`CP-010`). The integrator supplies it at instantiation, it is fixed after initialization, and it selects the strategy in the table below.

| Runtime class (`CP-014`) | `best-effort` (default) | `strict` |
|---|---|---|
| Endpoint setup | initialization fails | initialization fails |
| Peer unavailable | step completes; send skipped or receive miss | step fails |
| Send failure | step fails | step fails |
| Receive failure | frame dropped; previous values held | step fails |
| Frame rejection | dropped and counted; no partial apply | step fails |
| Fill/queue policy | step fails | step fails |

Fatal classes fail under both values; `failure_strategy` governs only the recoverable ones (`CP-014`).
