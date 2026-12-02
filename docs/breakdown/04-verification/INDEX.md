---
title: Verification
summary: The test ladder and the default gate that prove generated sources, the native build, and the packaged FMU.
---

# Verification

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **INFO-003** [Value-reference and wire-field namespaces](value-reference-and-wire-field-namespaces.md) — FMI value references are zero-based declaration order with parameters included, while wire fields are 1..n over input/output signals only.
- **TEST-001** [Test strategy](test-strategy.md) — Seven pytest markers grade the fault class; the SysML-free suite covers the core and CLI, with generated sources, the CMake build, and the packed FMU as the artifacts under test.
- **TEST-002** [Interop matrix for generated artifacts](interop-matrix-for-generated-artifacts.md) — Sender and receiver FMUs built from one interface exchange frames over ZMQ; the current matrix still carries transitional mode rows.
- **TEST-003** [Data interface conformance](data-interface-conformance.md) — Verifies CP-008 payload backends, wire field numbering, and parameter exclusion on the generated artifact.
- **TEST-004** [Transport parameter matrix](transport-parameter-matrix.md) — Verifies CP-010 transport names, endpoint ownership, initialization failure, and parameter locking.
- **TEST-005** [Delivery and fill matrix](delivery-and-fill-matrix.md) — Verifies CP-011 queue strategies and CP-012 fill behavior across data types.
- **TEST-006** [Addon output contract](addon-output-contract.md) — Verifies CP-013 addon outputs stay off the wire, reuse declared outputs, and otherwise take the next free value reference.
- **TEST-007** [Failure handling and strategy matrix](failure-handling-and-strategy-matrix.md) — Verifies CP-014 failure classes and CP-015 best-effort and strict recovery.
- **TEST-008** [Artifact determinism and inspection](artifact-determinism-and-inspection.md) — Verifies CP-004 equal-input byte identity, stable GUID, and packaged-FMU inspection.
- **TEST-009** [Intent boundary checks](intent-boundary-checks.md) — Verifies the intent boundaries: no equations, no Python endpoint, no external ingestion, and no runtime environment fallback.
<!-- pb:index:end -->
