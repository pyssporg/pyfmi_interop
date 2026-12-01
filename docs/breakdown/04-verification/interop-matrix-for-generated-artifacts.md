---
id: TEST-002
type: test
title: Interop matrix for generated artifacts
summary: Sender and receiver FMUs built from one interface exchange frames in all three channel modes before the guarantee holds.
date: 2026-12-01
status: current
---

# Interop matrix for generated artifacts

## Purpose

The verifier claiming that artifacts from one interface always interoperate needs the sender-FMU to receiver-FMU matrix as evidence; without it, byte compatibility is assumed from codec conformance alone.

---

The guarantee is only as good as the pair that was run, so the matrix is a live test. `tests/e2e/test_channel_matrix.py:256` builds a sender and a receiver artifact from one `ModelSpec` — one interface with both an input and an output, narrowed per build through `BuildConfig.role` — and runs each in its own process through the FMI 2.0 C ABI, exchanging frames over `zmq`.

The three rows are `single`, `fan-out`, and `fan-in`, parametrized by `_MODES` at `tests/e2e/test_channel_matrix.py:32`; `zmq` is the only transport that claims channel semantics, so it is the only column (`CP-009`). Evidence status: covered for byte-level interoperation in every mode.

This cannot prove delivery: the assertion is that a value arrived, never sample preservation under loss, and receive is latest-wins unless a queue is selected (`CP-011`). The failure condition is a green suite that never loaded a generated FMU as both ends, or a mode whose row is skipped.
