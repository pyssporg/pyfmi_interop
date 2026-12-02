---
id: IMP-022
type: imp
title: Remove channel mode from the build contract
summary: Remove single/fan-out/fan-in from BuildConfig and make role the only channel choice, with topology handled by the transport.
date: 2026-12-02
status: suggested
---

# Remove channel mode from the build contract

## Purpose

The maintainer aligning the build with the channel contract uses this open work item to remove topology from artifact selection; without it, a sender or receiver must be rebuilt per peer topology and `single` remains a label with no runtime effect.

---

**Question:** can role alone select the sender part, receiver part, or both, with peer topology left to the transport?

Current code still carries `BuildConfig.mode` into the model, codec, CLI, adapter, and URI (`src/pyfmi_interop/core/spec.py:39`, `src/pyfmi_interop/core/channel.py:13`). `single` is runtime-identical to `fan-out`; only ZMQ `fan-in` changes the socket arrangement and subscription replay (`src/transport/src/zmq_transport.cpp:186`, `:244`). The product contract now removes mode (`CP-009`).

- Acceptance: delete `mode` from `BuildConfig`, `ModelDefinition`, `ChannelMode`, generated codec, `model.json`, `transport.json`, URI, CLI, and adapter; keep `role` values `sender`/`receiver`/`adapter`/`none`.
- Acceptance: one ZMQ transport strategy carries one sender to many receivers and many senders to one receiver, with ownership still inferred from supplied endpoints.
- Acceptance: tests cover role × ownership plus multi-sender and multi-receiver, with no `mode` assertions.
- Blocked by: replacing the ZMQ `fan-in` XSUB/XPUB and subscription-replay branch with a mode-free strategy that preserves current behavior.
- Done when: a generic sender FMU and receiver FMU exchange values without a mode field, and the adapter no longer carries one.
