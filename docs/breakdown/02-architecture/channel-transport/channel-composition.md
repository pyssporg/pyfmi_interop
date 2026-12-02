---
id: INFO-006
type: info
title: Channel composition
summary: An adapter is one Channel with both sockets, not a third implementation.
date: 2026-12-02
status: current
---

# Channel composition

## Purpose

The maintainer checking adapter drift uses this leaf to see which Channel sockets a generated artifact includes; without it, the adapter facade becomes a separate runtime contract.

---

One `Channel` implementation serves every role; the role contract that selects its parts is `CP-009`. A sender artifact instantiates a Channel with one sending socket, and a receiver instantiates the same type with one receiving socket. An adapter instantiates one Channel with both sockets, sharing one codec, transport backend, and parameter set. It is not a third implementation, a separate adapter class, or a second FMU artifact.

The runtime-composition failure is any adapter behavior that cannot be expressed as one Channel with both sockets, such as an adapter-only queue or a separate adapter delivery path. Sockets and endpoint ownership stay with `CP-010`.
