---
id: INFO-007
type: info
title: Wire envelope v3
summary: The 56-byte little-endian envelope, its topic-first model id, payload format tag, and CRC checks.
date: 2026-12-02
status: current
---

# Wire envelope v3

## Purpose

The integrator decoding a frame or implementing a peer uses this leaf to see the exact envelope bytes and model-id derivation; without it, a decoder guesses offsets and silently rejects or misreads frames.

---

`src/pyfmi_interop/core/wire/` and `src/runtime/src/wire.cpp` are the only framing implementations. Version 3 is 56 bytes, little-endian, and packed with no padding. The model id comes first so a transport can subscribe to it without parsing the frame (`INFO-008`).

| Offset | Width | Field |
|---:|---:|---|
| 0 | 8 | `model_id`, topic first; the first 8 bytes are the ZMQ subscription prefix |
| 8 | 4 | magic `PFMI` |
| 12 | 2 | `version` u16 = 3 |
| 14 | 2 | `header_size` u16 = 56 |
| 16 | 4 | `instance` u32 |
| 20 | 8 | `sequence` u64 |
| 28 | 8 | `timestamp_ns` u64 |
| 36 | 4 | `payload_length` u32 |
| 40 | 4 | `payload_crc32` u32 over the payload |
| 44 | 2 | `payload_format` u16: 0 opaque, 1 protobuf, 2 packed |
| 46 | 2 | `flags` u16 = 0 |
| 48 | 4 | `reserved` u32 = 0 |
| 52 | 4 | `header_crc32` u32 over bytes [0, 52) |

Both CRCs are CRC-32/ISO-HDLC (IEEE 802.3). Equal model, payload, instance, sequence, timestamp, and format produce byte-identical frames, and the codec never reads a clock.

The model id is the first 8 bytes of SHA-256 over the domain `pyfmi_interop.model-id.v3\0`, then the model name and a NUL, then each wire signal sorted by (FMI value reference, name): name and NUL, direction u8, FMI value reference u32 LE, data type u8. Parameters are excluded, so a wire-interface change moves the id and topic (`CP-009`); a parameter change that shifts a wire reference also moves it. `CP-008` fixes the payload backends.
