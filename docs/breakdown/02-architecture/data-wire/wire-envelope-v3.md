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

The maintainer changing framing or implementing a peer uses this node for the envelope and model-id derivation; without it, a decoder guesses offsets.

---

The build-side and native runtime wire codecs are the only framing implementations. Version 3 is 56 little-endian bytes, no padding; the model id comes first (`CP-009`).

| Offset | Width | Field |
|---:|---:|---|
| 0 | 8 | `model_id`, topic first |
| 8 | 4 | magic `PFMI` |
| 12 | 2 | `version` u16 = 3 |
| 14 | 2 | `header_size` u16 = 56 |
| 16 | 4 | `instance` u32 |
| 20 | 8 | `sequence` u64 |
| 28 | 8 | `timestamp_ns` u64 |
| 36 | 4 | `payload_length` u32 |
| 40 | 4 | `payload_crc32` u32 of payload |
| 44 | 2 | `payload_format` u16: 0 opaque, 1 protobuf, 2 packed |
| 46 | 2 | `flags` u16 = 0 |
| 48 | 4 | `reserved` u32 = 0 |
| 52 | 4 | `header_crc32` u32 of [0, 52) |

Both CRCs are CRC-32/ISO-HDLC; frame bytes are deterministic (`CP-004`); the codec reads no clock.

The model id is the first 8 bytes of SHA-256 over `pyfmi_interop.model-id.v3\0`, the model name and NUL, then each `INFO-003` wire signal sorted by (FMI value reference, name): name and NUL, direction u8, FMI value reference u32 LE, data type u8. Wire-interface changes move the id and topic (`CP-009`); a parameter change that shifts a wire reference does too. `CP-008` fixes the payload backends.
