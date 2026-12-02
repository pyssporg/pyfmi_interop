---
title: Data and wire
summary: Wire field numbering, data types, payload backends, the v3 envelope, and the FMI and wire namespaces.
---

# Data and wire

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **CP-008** [Data interface](data-interface.md) — The build selects protobuf or packed over the interface's INPUT/OUTPUT signals; opaque is unsupported, and parameters stay off the wire.
- **INFO-003** [Value-reference and wire-field namespaces](value-reference-and-wire-field-namespaces.md) — FMI value references are zero-based declaration order with parameters included, while wire fields are 1..n over input/output signals only.
- **INFO-005** [Signal data types](signal-data-types.md) — The four signal data types, their FMI and wire encodings, and the values fill and start use.
- **INFO-007** [Wire envelope v3](wire-envelope-v3.md) — The 56-byte little-endian envelope, its topic-first model id, payload format tag, and CRC checks.
<!-- pb:index:end -->
