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

The maintainer adding or mapping a signal uses this node to see the legal data types and their FMI and wire encodings; without it, a value passes the build but cannot round-trip through the other facade.

---

A signal's declared data type fixes the FMI type, wire encoding, and capacity; the build validates the enum, the capacity, and the initial-value type.

| `data_type` | FMI type | Packed | Protobuf | Capacity | Null default |
|---|---|---|---|---|---|
| `real` | Real | `float64` little-endian | double | 0 | NaN |
| `integer` | Integer | `int32` little-endian | `sint64` (decoded to `int32`) | 0 | 0 |
| `boolean` | Boolean | `uint8` 0/1 | bool | 0 | false |
| `string` | String | `uint32` length + UTF-8 | `bytes` (bounded by capacity) | positive bytes | empty string |

`DataType.number` freezes the wire enum: real `1`, integer `2`, boolean `3`, string `4`; `0` unspecified. `Direction.number` is input `1`, output `2`, parameter `3`.

Null defaults are the table's per-type empty values (`CP-012` picks start, last-valid, or error). Integer is signed 32-bit; the build type-checks an authored start, not its range. String capacity is a positive UTF-8 byte count; values contain no NUL. Build and packed codecs reject over-capacity strings; packed rejects non-`int32` integers. The generated runtime truncates one byte below capacity and narrows a protobuf integer to the FMI range; peers must respect them.
