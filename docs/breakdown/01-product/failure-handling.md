---
id: CP-014
type: capability
title: Failure handling
summary: Build failures and runtime transport, wire, step, and policy errors a generated FMU exposes, classified fatal or recoverable.
date: 2026-12-01
status: current
---

# Failure handling

## Purpose

The integrator diagnosing a failed build or run uses this node to know which stage failed and whether the class is recoverable; without it, a rebuild is attempted for a deployment error.

---

Failures divide into build failures and runtime errors. The owner defines the trigger; this node defines the class.

A build failure yields no artifact: interface validation (`CP-008`, `CP-009`, `CP-013`); fix input and rebuild.

Runtime errors surface after the artifact exists. Frames are not acknowledged; an unreadable frame is a wire rejection.

| Runtime error | Owner | Class |
|---|---|---|
| Endpoint setup (bind conflict, bad address) | `CP-010` | fatal |
| Peer unavailable (connection refused, no listener) | `CP-010` | recoverable |
| Send failure | `CP-010` | fatal |
| Receive failure | `CP-010` | recoverable |
| Frame rejection (malformed, CRC, model-id mismatch, wrong format) | `CP-008`, `CP-009` | recoverable |
| Fill `error` or queue `fifo-error` | `CP-011`, `CP-012` | fatal |

A failure is never a default. Recoverable classes follow `failure_strategy` (`CP-015`); fatal classes always fail and need a rebuild or re-instantiation.
