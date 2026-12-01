---
id: IMP-020
type: imp
title: Adapter build API lacks queue and fill
summary: The adapter build accepts serialization, role, prefix, and mode, but not the delivery queue, capacity, or fill policy.
date: 2026-12-01
status: suggested
---

# Adapter build API lacks queue and fill

## Purpose

The integrator building an adapter uses this open candidate to see that delivery policy stops at the interop facade; without it, an adapter silently runs latest-only while the product promises a selectable queue and fill.

---

**Question:** can the adapter build select the `CP-011` queue and `CP-012` fill policy?

No. `adapter_from_reduction` accepts `component`, `serialization`, `role`, `prefix`, and `mode` (`src/pyfmi_interop/core/adapter_model.py:162`); `AdapterModel` has no `queue`, `queue_capacity`, or `fill` field (`:130`). The rendered hook takes one frame, applies it, and returns on a gap (`src/pyfmi_interop/core/adapter_render.py:665`), so it has no FIFO and no fill branch. These are build-time choices, not FMI variables; the interface-variable gap is `IMP-016`.

- Acceptance: the adapter build accepts `queue`, `queue_capacity`, and `fill`; its step applies the selected FIFO policy and fill per type; a matrix test proves the adapter matches the interop facade.
- Blocked by: `AdapterModel`, its JSON, and the rendered hook need the delivery fields.
- Done when: adapter evidence appears under `TEST-005`.
