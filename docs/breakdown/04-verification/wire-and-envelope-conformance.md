---
id: TEST-003
type: test
title: Wire and envelope conformance
summary: Verifies the v3 56-byte envelope, model id, payload format tag, CRCs, and payload backends on generated artifacts.
date: 2026-12-02
status: current
---

# Wire and envelope conformance

## Purpose

The verifier checking a frame or a generated FMU's payload uses this leaf to run the envelope and payload checks; without it, a peer's decode assumption passes as compatibility.

---

Evidence status: covered. `tests/core/test_wire.py` pins the v3 header, model id, format tag, and rejection cases, `src/runtime/tests/test_wire.cpp` pins the native codec, `tests/core/test_wire_conformance.py` compares generated C++ and Python frames, and `tests/e2e/test_external_fmu_loader.py` exchanges `protobuf` and `packed` artifacts through FMPy.

1. The header is 56 bytes with `model_id` first, `PFMI`, version 3, and header size 56 (`INFO-007`).
2. The model id hashes the documented domain, model name, and wire records; parameters and addons are excluded (`CP-009`).
3. `payload_format` tags `0` opaque, `1` protobuf, and `2` packed, and a mismatch is rejected rather than guessed (`CP-008`).
4. Both CRCs are CRC-32/ISO-HDLC; header CRC covers bytes `[0, 52)` and payload CRC covers the payload only.
5. Wire fields are INPUT/OUTPUT only, `1..n` in canonical name order; parameters and addons are absent (`INFO-003`).
6. A `protobuf` build ships its schema, a `packed` build uses the positional layout, and an unknown backend fails generation.

Passing means the same interface decodes at both ends through the shipped contract. The failure condition is a green round trip that never used the shipped schema or silently numbered a parameter onto the wire.
