---
title: Product
summary: The public build/runtime interface, delivery and fill behavior, addon outputs, failure strategy, and the use cases a generated model serves.
---

# Product

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **CP-004** [Public interface](public-interface.md) — A caller supplies IR JSON or a ModelSpec plus BuildConfig and receives a valid deterministic FMI 2.0 CoSimulation FMU; the FMU is the only runtime interface.
- **CP-011** [Delivery interface](delivery-interface.md) — Build-time queue strategy decides what a sender offers each step and what a receiver exposes when no new message arrives; gap fill belongs to `CP-012`.
- **CP-012** [Fill strategy](fill-strategy.md) — Build-time gap behavior for a sender with no new set calls or a receiver with no frame: last-valid, null, start, or error.
- **CP-013** [Addon outputs](addon-outputs.md) — Generated FMUs carry off-wire addon outputs that reuse a declared output or append after the runtime parameters.
- **CP-015** [Failure strategy](failure-strategy.md) — One runtime failure_strategy parameter selects best-effort or strict behavior per runtime error class.
- [Product use cases](use-cases/INDEX.md) — The integrator scenarios a generated model serves.
<!-- pb:index:end -->
