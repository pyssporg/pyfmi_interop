---
id: TEST-002
type: test
title: Interop matrix for generated artifacts
summary: Sender, receiver, and adapter FMUs built from one interface exchange frames over ZMQ in both endpoint-ownership arrangements.
date: 2026-12-02
status: current
---

# Interop matrix for generated artifacts

## Purpose

The verifier claiming that artifacts from one interface always interoperate needs the sender-FMU to receiver-FMU matrix as evidence; without it, byte compatibility is assumed from codec conformance alone.

---

`tests/e2e/test_channel_matrix.py` builds artifacts from one `ModelSpec` — an interface with both an input and an output, narrowed per build through `BuildConfig.role` — and runs each in its own process through the FMI 2.0 C ABI, exchanging frames over `zmq`.

The matrix carries the target rows: `test_sender_and_receiver_interoperate` runs both endpoint-ownership arrangements (`sender-binds` and `receiver-binds`), and `test_sender_adapter_receiver_interoperate` runs a sender through an adapter to a receiver. An adapter is the same runtime with both sockets (`INFO-006`), so it needs no separate implementation.

Evidence status: covered for the three rows above; the suite passes locally. This cannot prove delivery: the assertion is that a value arrived, never sample preservation under loss, and receive is latest-wins unless a queue is selected (`CP-011`, `TEST-005`).

The failure condition is a green suite that never loaded a generated FMU as both ends, or a role/ownership row that is skipped.
