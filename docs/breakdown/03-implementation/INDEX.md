---
title: Implementation
summary: The scheduler, transport runtime, FMI facade, and packaging that execute and bundle a generated model.
---

# Implementation

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **INFO-005** [Realtime scheduler](scheduler.md) — The scheduler owns the fixed-step loop, preallocated frames, and deadline accounting.
- **INFO-006** [Transport runtime](transport.md) — src/runtime/ exposes one Transport interface and one registry; loopback lives there, and the other backends live in src/transport/.
- **INFO-007** [FMI facade](fmi-facade.md) — Each artifact's FMI 2.0 facade maps fmi2 functions onto one ModelRuntime and contains no model equations; the core and the adapter never share a binary.
- **INFO-013** [Bind/connect variants for one interface](bind-connect-variants-for-one-interface.md) — One interface yields four channel variants; mode is a BuildConfig choice baked per artifact.
- **INFO-014** [ZeroMQ backend](zeromq-backend.md) — The zmq backend moves frames as a two-frame multipart message over topic-prefixed PUB/SUB sockets, with URI grammar and subscription resend.
- **INFO-015** [FMU packaging](fmu-packaging.md) — packaging.py writes the deterministic FMI 2.0 archive and its self-describing resources from the generated model.
<!-- pb:index:end -->
