---
id: INFO-008
type: info
title: Transport registry
summary: The registered transport names and which of them a given build enables.
date: 2026-12-02
status: current
---

# Transport registry

## Purpose

The maintainer changing a backend or reading a build uses this node to see which transport names that build registers; without it, a configured name looks supported when the build omitted it.

---

Availability is a build fact. `loopback`, `udp`, `tcp`, and `unix` are registered in every build; `zmq` is registered only when the build enables ZeroMQ, which requires libzmq to be present. 
The registered set is therefore build-specific, and a name omitted from a build has no factory. Selecting that name is a transport-selection failure owned by `CP-010` and classified in `CP-014`, not an availability fallback. Endpoint ownership and bind/connect are also `CP-010`.
