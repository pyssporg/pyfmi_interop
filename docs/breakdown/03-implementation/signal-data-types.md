---
id: INFO-005
type: info
title: Signal data types
summary: The four signal data types, their FMI and wire encodings, and the values fill and start use.
date: 2026-12-02
status: current
---

# Signal data types

## Purpose

The integrator mapping a signal to an FMI variable and a peer decoder uses this leaf to see the legal types and their wire forms; without it, a value passes the build but cannot round-trip through the other facade.

---

`Signal.data_type` fixes the FMI type, wire encoding, valid capacity, and null-fill value in `src/pyfmi_interop/core/ir.py`.

| `data_type` | FMI type | Packed | Protobuf | Capacity |
|---|---|---|---|---|
| `real` | Real | `float64` little-endian | double | 0 |
| `integer` | Integer | `int32` little-endian | int32 | 0 |
| `boolean` | Boolean | `uint8` 0/1 | bool | 0 |
| `string` | String | `uint32` length + UTF-8 | string | positive bytes |

`DataType.number` is frozen for the wire enum: real `1`, integer `2`, boolean `3`, string `4`; `0` means unspecified. `Direction.number` is input `1`, output `2`, parameter `3`.

Rules:

- `real` accepts a finite authored start; `null` fill writes NaN.
- `integer` is signed 32-bit; an out-of-range start or value is rejected.
- `boolean` is 0 or 1 on the wire; `null` fill writes false.
- `string` capacity counts UTF-8 bytes, must be positive, and values must contain no NUL; `null` fill writes an empty string.
- `start` uses the authored initial value, `last-valid` holds, and `error` fails the step.

Config fields are strings and integers; `queue_depth` is an integer addon. A value that cannot round-trip is an error, never truncated.
