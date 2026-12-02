---
id: INFO-003
type: info
title: Value-reference and wire-field namespaces
summary: FMI value references are zero-based declaration order with parameters included, while wire fields are 1..n over input/output signals only.
date: 2026-12-02
status: current
---

# Value-reference and wire-field namespaces

## Purpose

The maintainer changing the interface or wire numbering uses this node to keep the FMI and wire number spaces apart; without it, a parameter edit is assumed to renumber the wire.

---

The generated FMU carries one variable set under two namespaces. FMI value references are zero-based in declaration order, parameters included, and are owned by the interface model that seeds the facade. Wire fields are `1..n` over INPUT/OUTPUT signals only in canonical name order; parameters and addon outputs are excluded (`CP-008`, `CP-013`). The wire model id hashes the wire signals, so a parameter default change moves neither the field numbers nor the topic (`CP-009`).

The failure condition is code that derives a wire field from a value reference, which shifts every field when a parameter is declared, or a schema that numbers a parameter onto the wire. The verifier checks this split in `TEST-003`.
