---
title: Verification
summary: The test ladder and the default gate that prove generated sources, the native build, and the packaged FMU.
---

# Verification

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **INFO-003** [Value-reference and wire-field namespaces](value-reference-and-wire-field-namespaces.md) — FMI value references are zero-based declaration order with parameters included, while wire fields are 1..n over input/output signals only.
- **TEST-001** [Test strategy](test-strategy.md) — Seven pytest markers grade the fault class; generated sources, the native build, and the packed FMU are the artifacts under test.
- **TEST-002** [Interop matrix for generated artifacts](interop-matrix-for-generated-artifacts.md) — Sender, receiver, and adapter FMUs built from one interface exchange frames over ZMQ in both endpoint-ownership arrangements.
- **TEST-003** [Wire and envelope conformance](wire-and-envelope-conformance.md) — Verifies the v3 56-byte envelope, model id, payload format tag, CRCs, and payload backends on generated artifacts.
- **TEST-004** [Transport ownership matrix](transport-parameter-matrix.md) — Verifies transport names, endpoint binding and connecting, initialization failure, parameter locking, and the ZMQ prefix filter.
- **TEST-005** [Delivery and fill matrix](delivery-and-fill-matrix.md) — Verifies queue strategies, per-type fill, and queue_depth for sender, receiver, and adapter in the single FMI facade.
- **TEST-006** [Addon output contract](addon-output-contract.md) — Verifies addon outputs stay off the wire, reuse declared outputs, and otherwise take the next free value reference.
- **TEST-007** [Failure handling and strategy matrix](failure-handling-and-strategy-matrix.md) — Verifies failure classes and best-effort and strict recovery in the single FMI facade.
- **TEST-008** [Artifact determinism and inspection](artifact-determinism-and-inspection.md) — Verifies equal-input byte identity, the stable GUID, and packaged-FMU inspection.
- **TEST-009** [Intent boundary checks](intent-boundary-checks.md) — Verifies no equations, no Python endpoint, no external ingestion, and no runtime environment fallback.
<!-- pb:index:end -->
