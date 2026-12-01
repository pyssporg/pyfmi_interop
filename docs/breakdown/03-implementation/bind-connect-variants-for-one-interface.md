---
id: INFO-013
type: info
title: Bind/connect variants for one interface
summary: One interface yields four channel variants; mode is a BuildConfig choice baked per artifact.
date: 2026-12-01
status: current
---

# Bind/connect variants for one interface

## Purpose

The generator choosing a channel arrangement, and the verifier proving artifacts interoperate, need the four mode-by-role variants and their owners; without it, fan-in is assumed to work because Python implements it.

---

One interface, built twice, gives two artifacts that must meet on the wire. Role is derived from causality and may only be narrowed (`core/roles.py:24-67`), and it changes the transport direction, not the variable set (`adapter_render.py:584-586`). Channel mode then chooses which end binds — fan-out is the default — giving the four mode-by-role variants whose concrete ZMQ socket shapes, URI grammar, and resubscribe live in `INFO-014`.

Mode belongs in `BuildConfig.mode`, beside `serialization` and `role`. Baked per artifact, it keeps the artifact self-describing and packaging deterministic; a runtime-selected mode is deferred, not rejected.

Fan-out and fan-in are implemented in `src/transport/src/zmq_transport.cpp`, and the four variants are advertised for `zmq` alone: TCP, UDP, Unix, and loopback stay single-peer.

The failure condition is an artifact that binds the wrong side, which presents as silent no-delivery rather than an error.
