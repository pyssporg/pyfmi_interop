---
id: CP-003
type: capability
title: Byte transport contract
summary: The repository defines the wire frame and one Transport interface; the loopback backend is always built, and no protocol binding ships.
date: 2026-11-24
status: current
---

# Byte transport contract

A transport carries wire frames; it does not interpret the model interface.

- **Boundary:** the repository owns the envelope and the `Transport` interface,
  not a protocol. There is no adapter catalogue or compile-gated protocol stub.
- **Frames:** exchange uses whole wire frames as non-owning byte spans; a
  backend allocates queues or buffers in `initialize()`, never in `send` or
  `receive`.
- **Loopback:** the in-process backend is always built and is the only backend
  needed for single-process tests.
- **Byte transports:** `loopback`, `udp`, `tcp`, `unix`, and `zmq` name the
  byte carriers; the CLI lists the same names and the registry is authoritative
  at run time. Framing is the only contract this repository defines for them.
  `unix` is a single-host `AF_UNIX` datagram carrier, not a stream protocol;
  `zmq` carries one multipart message per frame.
- **Deployment:** transport configuration comes only from build-time metadata
  (role, serialization, model-id topic, generated parameter lookup) and the
  model's `parameter` interface (`transport`, `bind_address`, `peer_address`)
  resolved when initialization mode is exited. The process environment is never
  read. A missing or empty `transport` value for a non-`none` role is an error
  at `fmi2ExitInitializationMode`, never a loopback default. Endpoints stay out
  of SSD/SSP; the SSV parameter set supplies runtime values. `queue_depth` and
  `deadline_s` are documented keys in `resources/transport.json` that the C++
  runtime does not consume.
- **Initialization-only:** the parameter interface is configuration, not state:
  FMI `causality="parameter"`, `variability="fixed"`, writable in the
  instantiated state and in Initialization Mode, and locked after
  `fmi2ExitInitializationMode`; never a wire field. Runtime behaviour belongs
  in `in` ports (FMI `causality="input"`), not parameters.
- **Failure:** an unknown transport name or parameter value is reported and
  makes initialization fail; there is no silent fallback to loopback or
  another backend.
