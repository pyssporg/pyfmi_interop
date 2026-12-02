---
id: TEST-002
type: test
title: Interop matrix for generated artifacts
summary: Sender, receiver, and adapter FMUs exchange frames over ZMQ in one-one, fan-out, fan-in, and adapter rows, both linked directly and loaded as packaged FMUs by FMPy.
date: 2026-12-02
status: current
---

# Interop matrix for generated artifacts

## Purpose

The verifier claiming that artifacts from one interface always interoperate needs the sender-FMU to receiver-FMU matrix as evidence; without it, byte compatibility is assumed from codec conformance alone.

---

`tests/e2e/fmu_builder.py` builds one `ModelSpec` — an input and an output — narrowed per build through `BuildConfig.role`. `tests/e2e/test_channel_matrix.py` loads each generated library through the FMI 2.0 C ABI, exchanging frames over `zmq`. `tests/e2e/test_external_fmu_loader.py` hands the packaged `.fmu` to FMPy, which extracts the archive, loads the binary from `binaries/<platform>/`, and drives the same exchange.

The matrix carries one-one (`test_sender_and_receiver_interoperate`, both ownership arrangements), adapter (`test_sender_adapter_receiver_interoperate`), fan-out (`test_external_loader_fans_out_to_two_receivers`), and fan-in (`test_external_loader_fans_in_two_senders`) rows. External-loader rows cover `protobuf` and `packed`; fan-in uses a FIFO receiver so both sender values are observed. Fan-out/fan-in are ZMQ deployment topologies; TCP still accepts one peer. An adapter is the same runtime with both sockets (`INFO-006`).

Evidence status: covered by direct runner and FMPy. It proves a value arrived, not sample preservation under loss; receive is latest-wins unless queued (`CP-011`, `TEST-005`). No SSP/SSV test exists, so SSP composition is caller tooling and unverified; end-to-end tests pair generated FMUs over ZMQ (`CP-007`).

The failure condition is a green suite that never loaded a packaged `.fmu` as both ends, or a role/ownership/backend/topology row that is skipped.
