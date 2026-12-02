---
id: CP-014
type: capability
title: Failure handling
summary: Build failures and runtime transport, wire, step, and policy errors a generated FMU exposes, classified fatal or recoverable.
date: 2026-12-02
status: current
---

# Failure handling

## Purpose

The maintainer placing a new error uses this node to see which plane owns the trigger and whether the class is fatal or recoverable; without it, a deployment error triggers a rebuild or a wire error disappears.

---

Failures divide into build failures and runtime errors. A build failure yields no artifact: interface validation (`CP-008`, `CP-009`, `CP-013`) rejects the input, and the fix is to correct it and rebuild.

Runtime errors surface only after the FMU exists, and frames are never acknowledged, so an unreadable frame is a wire rejection rather than a retry.

The architecture mapping is what this node owns. A fatal runtime error returns `fmi2Error` from initialization or `fmi2DoStep`; the instance cannot continue and must be re-instantiated or the run aborted. A recoverable error lets the step complete, and the per-class behavior under each strategy is `CP-015`. Each plane owns its trigger (`CP-008`, `CP-009`, `CP-010`, `CP-011`, `CP-012`).

A failure is never a default. Silent recovery, a retried partial step, or a fatal class that returns success are all violations.
