---
id: INFO-012
type: info
title: Data, channel, and transport planes
summary: Serialization, channel mode, and byte transport are three planes with disjoint ownership and no cross-plane leaks.
date: 2026-12-01
status: current
---

# Data, channel, and transport planes

## Purpose

The generator and transport maintainer separating payload, channel ownership, and byte movement need one owner per plane, so a topic or bind decision cannot hide in the codec; without it, fan-in and a new payload format each edit three layers.

---

Three planes, each answering one question, and no plane answers another's.

| Plane | Owns | Must not own |
| --- | --- | --- |
| Data | typed signals, payload schema, payload format id, field numbering | topics, socket shape, bind ownership |
| Channel | role direction, mode, bind ownership, topic identity | payload bytes, endpoint syntax |
| Transport | endpoint grammar, bind/connect syscalls, medium framing, delivery guarantee | topic meaning, payload format |

The data plane has three peers behind one registry — `protobuf`, `packed`, `opaque` — sharing `descriptor.py` and `naming.py`. The channel plane owns role, mode, bind ownership, and topic as `BuildConfig` metadata baked into each artifact; the other four transports are single-peer and carry no channel semantics. The transport plane has five registered backends and never parses the envelope.

The data descriptor carries no channel concept, and the `zmq` backend executes the socket choice it is given rather than deciding PUB/SUB per role.

The failure condition is a fourth plane, or a second place that decides a topic.
