---
id: CP-002
type: capability
title: Realtime execution contract
summary: The generated runtime advances by a fixed step with preallocated frames, no allocation in the step path, and visible deadline accounting.
date: 2026-11-09
status: current
---

# Realtime execution contract

## Purpose

The integrator relying on deterministic timing uses this node to decide what the runtime guarantees about step order and overruns; without it, a missed deadline is mistaken for normal execution.

---

The generated runtime executes a fixed-step plan with no allocation on the step path.

- The scheduler advances by `step_size_s`, and every rate group and signal rate is an integer multiple of that step, validated before generation.
- Each step carries a deadline, and an overrun is measured and surfaced through the policy: `Warn` keeps the schedule, `Skip` re-anchors, and `Fail` stops the run.
- Step order runs `consume inputs -> user_step -> publish outputs -> deadline accounting` (`src/runtime/src/fmi2_cs_api.cpp:923`, `src/runtime/src/scheduler.cpp:74`).
- An overrun or transport failure is reported; it is never disguised as a normal step.

- Now: `_validate_periods` rejects a rate group or signal that is not an integer multiple of the step (`src/pyfmi_interop/core/ir.py:454`).
- Now: the scheduler measures lateness and applies `Warn`, `Skip`, or `Fail` against the deadline (`src/runtime/src/scheduler.cpp:90`).
- Blocked by: nothing open; the step loop already runs exchange, step, then deadline accounting (`src/runtime/src/scheduler.cpp:74`).
- Done when: an overrun is reported through the chosen policy and never disguised as a normal step (`src/runtime/src/scheduler.cpp:98`).
