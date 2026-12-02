---
title: Architecture
summary: The one build path, three planes, runtime seams, and the structural contracts between generated model, runtime, wire, and transport.
---

# Architecture

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **CP-014** [Failure handling](failure-handling.md) — Build failures and runtime transport, wire, step, and policy errors a generated FMU exposes, classified fatal or recoverable.
- [Channel and transport](channel-transport/INDEX.md) — Role, direction, topic identity, the transport registry, and endpoint ownership.
- [Data and wire](data-wire/INDEX.md) — Wire field numbering, data types, payload backends, the v3 envelope, and the FMI and wire namespaces.
- **INFO-009** [Delivery, failure, and addon behavior](delivery-failure-addons.md) — The single facade implements queue, fill, failure_strategy, and the queue_depth addon for sender, receiver, and adapter.
- **INFO-010** [System decomposition](system-decomposition.md) — One build path and one runtime interface over three planes, with serialization and transport as the only runtime seams.
- **INFO-011** [External dependencies and their limits](external-dependencies-and-their-limits.md) — The external components the product rests on, the architectural contract each supplies, and the limit each imposes.
<!-- pb:index:end -->
