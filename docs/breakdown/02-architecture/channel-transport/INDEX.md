---
title: Channel and transport
summary: Role, direction, topic identity, the transport registry, and endpoint ownership.
---

# Channel and transport

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **CP-009** [Channel interface](channel-interface.md) — Causality derives the role, the wire model id derives the topic, and the transport carries one or many peers.
- **CP-010** [Transport interface](transport-interface.md) — The runtime transport and endpoint parameters select byte movement, peer count, and ownership; missing or unknown values fail initialization.
- **INFO-006** [Channel composition](channel-composition.md) — Role selects the same sender and receiver parts; an adapter is both, not a third channel implementation.
- **INFO-008** [Transport registry and endpoint ownership](transport-registry.md) — The five transport names, which parameter binds or connects, and the single-frame ZMQ topic filter.
<!-- pb:index:end -->
