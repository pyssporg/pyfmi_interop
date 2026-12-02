---
id: TEST-004
type: test
title: Transport parameter matrix
summary: Verifies CP-010 transport names, endpoint ownership, initialization failure, and parameter locking.
date: 2026-12-01
status: current
---

# Transport parameter matrix

## Purpose

The verifier wiring a generated FMU to a peer uses this leaf to run the `CP-010` endpoint checks; without it, a missing address looks like a silent loopback success.

---

Evidence status: covered. Names, URI parsing, failures, locking, and ownership are exercised.

1. `transport` accepts `loopback`, `udp`, `tcp`, `unix`, and `zmq`; an empty or unknown value fails `fmi2ExitInitializationMode` for a non-`none` role rather than defaulting to loopback (`src/runtime/tests/test_transport.cpp:165`, `src/runtime/tests/test_fmi2_api.cpp:724`, `:748`).
2. `loopback` takes no endpoint; `udp`, `tcp`, and `unix` require `local_address`, with `peer_address` optional; a Unix address is an absolute path or `@name` (`src/runtime/tests/test_transport.cpp:190`).
3. For `zmq`, the runtime infers `owner=local` when only `local_address` is supplied, `owner=peer` when only `peer_address` is supplied, and otherwise uses the canonical mode arrangement; publisher- and subscriber-owned fan-out and fan-in round trips pass (`src/runtime/tests/test_transport.cpp:209`, `:557`, `:672`; `tests/e2e/test_channel_matrix.py:265`). Adapter uses both addresses and the canonical arrangement.
4. Parameters are writable before initialization and locked after, and two instances bind independent endpoints (`src/runtime/tests/test_fmi2_api.cpp:574`, `src/runtime/tests/test_transport.cpp:469`). Runtime parameters are appended when missing and reused when declared (`tests/core/test_product_contract.py:170`).
5. Endpoints stay out of the SSP, the SSV supplies them, and no process environment is read (`tests/core/test_transport_config.py:45`).

Failure is a bad address that passes initialization or an endpoint from ambient state.
