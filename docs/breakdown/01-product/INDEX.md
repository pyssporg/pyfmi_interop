---
title: Product
summary: The public build/runtime interface, the data/channel/transport/delivery selection, and the use cases a generated model serves.
---

# Product

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **CP-004** [Public interface](public-interface.md) — A caller supplies IR JSON or a ModelSpec plus BuildConfig and receives a valid deterministic FMI 2.0 CoSimulation FMU; its fixed parameters are the only runtime surface.
- **CP-008** [Data interface](data-interface.md) — The build selects protobuf or packed over the interface's INPUT/OUTPUT signals; opaque is unsupported, and parameters stay off the wire.
- **CP-009** [Channel interface](channel-interface.md) — Causality derives the role, the build selects the topology, and the wire model id derives the topic.
- **CP-010** [Transport interface](transport-interface.md) — The runtime transport parameter and endpoint parameters select byte movement; missing or unknown values fail initialization.
- **CP-011** [Delivery interface](delivery-interface.md) — Build-time fill and queue strategies decide what a sender sends and what a receiver exposes when no new message arrives.
- **CP-012** [Fill strategy](fill-strategy.md) — Build-time gap behavior for a sender with no new set calls or a receiver with no frame: last-valid, null, start, or error.
- [Product use cases](use-cases/INDEX.md) — The integrator scenarios a generated model serves.
<!-- pb:index:end -->
