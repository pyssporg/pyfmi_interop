---
id: INFO-005
type: info
title: Realtime scheduler
summary: The scheduler owns the fixed-step loop, preallocated frames, and deadline accounting.
date: 2026-11-09
status: current
---

# Realtime scheduler

## Purpose

The runtime maintainer changing the step path needs one description of the implementation loop; without it, deadline accounting and frame reuse drift into unrelated layers.

---

The scheduler owns the clock, fixed-step loop, frame reuse, and deadline accounting; it owns the step order and no model behaviour.

- Now: `Scheduler::run_impl` exchanges at `simulation_time`, calls `step`, waits for the deadline, and records lateness and overruns (`src/runtime/src/scheduler.cpp:70-112`).
- Now: one preallocated `Sample` per signal is reused every step, with `values` and `valid` sized during initialization (`src/runtime/src/model_runtime.cpp:49-60`).
- Now: initialization may allocate, but the step path and deadline hooks must not (`src/runtime/include/pyfmi_interop/runtime/model_runtime.hpp:147-150`); a destination string that must grow is the documented exception.
- Now: an overrun follows one of three policies: `Warn` keeps the schedule, `Skip` re-anchors, and `Fail` stops with an error (`src/runtime/include/pyfmi_interop/runtime/scheduler.hpp:9-22`, `src/runtime/src/scheduler.cpp:99-105`).
- Now: an optional spin-wait trades CPU for lower wake-up latency, clamps to the step, is not the default, and does not change step semantics (`src/runtime/src/scheduler.cpp:13-27`).
- Done when: the standalone scheduler runs on the realtime thread while the synchronous facade calls `ModelRuntime::step` on the caller's thread (`src/runtime/src/fmi2_cs_api.cpp:31-32`), and a failure surfaces as an error, never a silent skip (`src/runtime/src/scheduler.cpp:70-112`).
