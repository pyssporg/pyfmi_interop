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

The scheduler owns the clock, the fixed-step loop, frame reuse, and deadline accounting; it never contains model behaviour. The step order is `advance by step_size_s -> consume inputs -> user_step -> publish outputs -> measure completion against the deadline` (`CP-002`).

- **Loop:** `Scheduler::run_impl` exchanges at `simulation_time`, calls `step`, waits on the deadline, and records lateness and overruns (`src/runtime/src/scheduler.cpp:70-112`).
- **Frames:** one preallocated `Sample` per signal count is reused every step, with `values` and `valid` sized during initialization (`src/runtime/src/model_runtime.cpp:49-60`).
- **Allocation:** initialization may allocate; the numeric step path does not, and the hooks that run inside the deadline must not allocate (`src/runtime/include/pyfmi_interop/runtime/model_runtime.hpp:147-150`). A transport copy that must grow a destination string is the documented exception.
- **Spin-wait:** an optional mode trades CPU for lower wake-up latency and clamps to the step; it is not the default and does not change step semantics (`src/runtime/src/scheduler.cpp:13-27`).
- **Thread:** the standalone scheduler runs on the realtime thread, while the synchronous FMI facade calls `ModelRuntime::step` on the caller's thread.
- **Failure:** a transport or hook failure is surfaced as an error; the scheduler never switches transports or skips silently.
