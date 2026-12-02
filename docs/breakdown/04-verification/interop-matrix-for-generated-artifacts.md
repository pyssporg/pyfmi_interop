---
id: TEST-002
type: test
title: Interop matrix for generated artifacts
summary: Sender and receiver FMUs built from one interface exchange frames over ZMQ; the current matrix still carries transitional mode rows.
date: 2026-12-01
status: current
---

# Interop matrix for generated artifacts

## Purpose

The verifier claiming that artifacts from one interface always interoperate needs the sender-FMU to receiver-FMU matrix as evidence; without it, byte compatibility is assumed from codec conformance alone.

---

The guarantee is only as good as the pair that was run, so the matrix is a live test. `tests/e2e/test_channel_matrix.py` builds a sender and a receiver artifact from one `ModelSpec` — one interface with both an input and an output, narrowed per build through `BuildConfig.role` — and runs each in its own process through the FMI 2.0 C ABI, exchanging frames over `zmq`.

The current matrix still parametrizes `single`, `fan-out`, and `fan-in` (`_MODES` at `tests/e2e/test_channel_matrix.py:35`). `CP-009` no longer treats those as build modes; the rows are transitional until `IMP-022` removes mode and replaces them with role × ownership plus multi-peer checks. Evidence status: partial against the mode-free target.

This cannot prove delivery: the assertion is that a value arrived, never sample preservation under loss, and receive is latest-wins unless a queue is selected (`CP-011`). The failure condition is a green suite that never loaded a generated FMU as both ends, or a role/peer case whose row is skipped.
