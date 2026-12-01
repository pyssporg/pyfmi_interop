---
id: IMP-007
type: imp
title: Make the FMU the only runtime interface
summary: The Python runtime client, the codec-side role, and the Python-only fan-in are gone; generated artifacts exchange frames in both channel modes.
date: 2026-12-01
status: implemented
---

# Make the FMU the only runtime interface

## Purpose

The maintainer auditing whether the FMU is now the only runtime interface uses this closed record to confirm the client, role, and fan-in were removed and the matrix passes; without it, the second endpoint cannot be shown gone.

---

**Question:** can the generated FMU replace every runtime client, leaving Python as the build path only?

Landed: the intent and the boundary now make the FMU the runtime interface (`CP-004`); `role` left the codec signature and `wire.json`; the `zmq` backend consumes a validated `BuildConfig.mode` instead of deriving PUB/SUB per role (`CP-009`); fan-in binds XSUB, connects PUB, and resends the subscription on peer attach (`CP-009`, `CP-010`); the mode reaches `model.json`, `runtime.json`, `transport.json`, and the transport URI; `tests/e2e/test_channel_matrix.py` runs sender and receiver artifacts for both modes over `zmq` (`TEST-002`); `pyfmi_interop.transport` and `.zmq_reference` are deleted, `__init__.__all__` is the build contract, and the ten facades are marked deprecated.

A generated model whose transport archive carries ZeroMQ now resolves libzmq at build time in `build_model`, so the packaged FMU links its transport instead of failing on undefined `zmq_*` symbols.

- Now: landed; the matrix passes for fan-out and fan-in, `ctest` is 4/4, and `ruff check src tests` is clean.
- Blocked by: nothing.
- Done when: met — both channel modes move a value from one generated artifact to another.
