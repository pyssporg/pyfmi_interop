---
title: Implementation
summary: The build and runtime configuration surfaces the code exposes.
---

# Implementation

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **INFO-004** [Configuration surface](configuration-surface.md) — The build-time and runtime settings the code exposes, and which of them are FMI interface variables.
- **INFO-005** [Signal data types](signal-data-types.md) — The four signal data types, their FMI and wire encodings, and the values fill and start use.
- **INFO-007** [Wire envelope v3](wire-envelope-v3.md) — The 56-byte little-endian envelope, its topic-first model id, payload format tag, and CRC checks.
- **INFO-008** [Transport registry and endpoint ownership](transport-registry.md) — The five transport names, which parameter binds or connects, and the single-frame ZMQ topic filter.
- **INFO-009** [Delivery, failure, and addon behavior](delivery-failure-addons.md) — The single facade implements queue, fill, failure_strategy, and the queue_depth addon for sender, receiver, and adapter.
<!-- pb:index:end -->
