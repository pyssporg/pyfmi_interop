---
id: IMP-015
type: imp
title: Separate FMI and wire namespaces and move the topic to v3
summary: FMI value references stay zero-based declaration order while wire fields are 1..n over signals, and the model id hashes name, direction, reference, and type.
date: 2026-12-01
status: implemented
---

# Separate FMI and wire namespaces and move the topic to v3

## Purpose

The verifier checking data-interface conformance uses this closed record to see why a parameter edit no longer moves the wire; without it, the two number spaces and the topic derivation are assumed, not traced.

---

**Question:** can one variable set carry FMI value references and wire field numbers without either renumbering the other, and does the topic follow the wire interface?

Landed: `assign_value_references` orders parameters after wire signals for the wire projection (`src/pyfmi_interop/core/ir.py:601`), while `assign_fmi_value_references` keeps zero-based declaration order with parameters included (`src/pyfmi_interop/core/ir.py:555`). The v3 model id hashes each wire signal's name, direction, value reference, and data type, so renames, direction changes, and renumbering move the topic and parameters do not (`src/runtime/src/wire.cpp:261`).

- Evidence: `tests/core/test_product_contract.py:104`, `:117`, `:128`, `:165`, `:190`, and `:207` pin the split, the v3 identity, and parameter exclusion on generated sources and the packed FMU.
- Evidence: `src/runtime/tests/test_wire.cpp:108` derives the v3 id and checks it moves on name, direction, and order.
- Done when: met — the namespaces are distinct, packed follows FMI reference order, and the topic moves only with the wire interface.
