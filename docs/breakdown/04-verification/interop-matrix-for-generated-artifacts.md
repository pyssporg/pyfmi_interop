---
id: TEST-002
type: test
title: Interop matrix for generated artifacts
summary: Sender and receiver FMUs built from one interface exchange frames in both channel modes before the guarantee holds.
date: 2026-12-01
status: current
---

# Interop matrix for generated artifacts

## Purpose

The verifier claiming that artifacts from one interface always interoperate needs the sender-FMU to receiver-FMU matrix as evidence; without it, byte compatibility is assumed from codec conformance alone.

---

The guarantee is only as good as the pair that was run, so the matrix is a live test. `tests/e2e/test_channel_matrix.py` builds a sender and a receiver artifact from one `ModelSpec` — one interface with both an input and an output, narrowed per build through `BuildConfig.role` — and runs each in its own process through the FMI 2.0 C ABI, exchanging frames over `zmq`.

The two rows are `fan-out` and `fan-in`; `zmq` is the only transport that claims channel semantics, so it is the only column. Each process is a `compile_runner` binary given the artifact's GUID and parameter references from `model.json`; the sender's `user_step` copies the input onto the published output, and the receiver asserts the value arrives. Ports come from `free_tcp_port`; toolchain gaps skip through `skip_reason`.

This cannot prove delivery: receive is latest-wins and send is best-effort (`INFO-006`), so the assertion is byte-level interoperation, never sample preservation. The failure condition is a green suite that never loaded a generated FMU as both ends.
