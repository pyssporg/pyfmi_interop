---
id: CP-015
type: capability
title: Failure strategy
summary: One runtime failure_strategy parameter selects best-effort or strict behavior per runtime error class.
date: 2026-12-01
status: current
---

# Failure strategy

## Purpose

The integrator tuning runtime recovery uses this node to choose how recoverable errors are handled and what remains fatal; without it, a best-effort run hides a lossy peer.

---

`failure_strategy` is the single runtime FMI parameter (`causality="parameter"`, `variability="fixed"`); it locks before initialization and applies to every class.

| Runtime class (`CP-014`) | `best-effort` | `strict` | Direction |
|---|---|---|---|
| Endpoint setup | initialization fails | initialization fails | fix the endpoint or free the address; re-instantiate |
| Peer unavailable | step completes; send skipped or receive miss | step fails | start the peer or fix the endpoint |
| Send failure | step fails | step fails | abort or re-instantiate; do not retry the partial step |
| Receive failure | frame dropped; previous values held | step fails | fix the peer |
| Frame rejection | dropped and counted; no partial apply | step fails | rebuild or fix the peer |
| Fill/queue policy | step fails | step fails | supply data or drain; policy change rebuilds |

Fatal classes fail under both values. Direction is the suggested fix, not another parameter.
