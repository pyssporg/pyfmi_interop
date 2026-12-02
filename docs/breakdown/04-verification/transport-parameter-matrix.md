---
id: TEST-004
type: test
title: Transport ownership matrix
summary: Verifies transport names, endpoint binding and connecting, initialization failure, parameter locking, and the ZMQ prefix filter.
date: 2026-12-02
status: current
---

# Transport ownership matrix

## Purpose

The verifier wiring a generated FMU to a peer uses this leaf to run the endpoint checks; without it, a missing address looks like a silent loopback success.

---

Evidence status: covered. `tests/core/test_transport_config.py` covers the packaged parameter contract, `src/runtime/tests/test_fmi2_api.cpp` covers initialization failure and locking, `src/runtime/tests/test_transport.cpp` covers all five backends, the ZMQ ownership rows pass in `tests/e2e/test_channel_matrix.py`, and `tests/e2e/test_external_fmu_loader.py` proves a packaged FMU rejects missing, empty, and unknown transport values plus a ZMQ role with no endpoint.

1. `transport` accepts `loopback`, `udp`, `tcp`, `unix`, and `zmq`; empty or unknown fails `fmi2ExitInitializationMode` for a non-`none` role (`INFO-008`, `CP-014`).
2. `loopback` takes no endpoint; `udp`, `tcp`, and `unix` require `local_address`, and a Unix address is an absolute path or `@name`.
3. ZMQ binds with `local_address` and connects with `peer_address`; a one-way role supplies exactly one, an adapter supplies both.
4. The SUB filter is the frame's leading 8-byte model id, and the transport never parses frame bytes.
5. Parameters are writable before initialization, locked after, and two instances bind independent endpoints; runtime parameters are appended when missing and reused when declared (`INFO-004`).
6. Endpoints stay out of the SSP, the SSV supplies them, and no process environment is read (`CP-003`, `CP-007`, `TEST-009`).

Failure is a bad address that passes initialization or an endpoint taken from ambient state.
