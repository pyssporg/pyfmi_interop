---
id: INFO-006
type: info
title: Channel composition
summary: Role selects the same sender and receiver parts; an adapter is both, not a third channel implementation.
date: 2026-12-02
status: current
---

# Channel composition

## Purpose

The maintainer checking adapter drift uses this leaf to see which channel parts a generated artifact includes; without it, the adapter facade becomes a separate runtime contract.

---

Role selects which channel parts run: `sender` includes publish, `receiver` includes consume, `adapter` includes both, and `none` includes neither. Both parts share the transport, wire codec, delivery settings, and runtime parameters.

An adapter is the composition of those parts, not a third implementation.

The failure condition is a generated adapter with channel behavior that cannot be expressed as sender plus receiver.
