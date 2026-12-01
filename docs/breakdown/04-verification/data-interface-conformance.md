---
id: TEST-003
type: test
title: Data interface conformance
summary: Verifies CP-008 payload backends, wire field numbering, and parameter exclusion on the generated artifact.
date: 2026-12-01
status: current
---

# Data interface conformance

## Purpose

The verifier checking a generated FMU's payload uses this leaf to run the `CP-008` checks; without it, a peer's decode assumption passes as compatibility.

---

Evidence status: covered. The checks run against generated sources and the packed `.fmu`, never an intermediate string.

1. Wire fields are INPUT/OUTPUT signals only, numbered `1..n` in canonical name order; parameters and addon outputs are absent (`tests/core/test_product_contract.py:104`, `:117`, `:190`).
2. A `protobuf` build carries format id 1, one tagged proto3 field per signal, and ships the schema a peer decodes with (`tests/core/test_serialization.py:65`, `tests/core/test_schema.py:246`).
3. A `packed` build carries format id 2 and concatenates values in FMI value-reference order, not wire field order, with the documented layout (`tests/core/test_serialization.py:84`, `tests/core/test_product_contract.py:207`, `:223`).
4. An `opaque` request emits only `wire.json` and no codec; an unknown backend name fails generation (`tests/core/test_product_contract.py:372`, `tests/core/test_serialization.py:40`, `:45`).
5. The frame carries the format id, and a backend mismatch is rejected rather than guessed (`tests/core/test_wire.py:186`, `tests/core/test_serialization.py:178`).

Passing means the same interface decodes at both ends through the shipped contract. The failure condition is a green round trip that never used the shipped schema or silently numbered a parameter onto the wire.
