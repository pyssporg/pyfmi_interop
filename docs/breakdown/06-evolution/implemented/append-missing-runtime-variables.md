---
id: IMP-021
type: imp
title: Append missing runtime parameters and addon outputs
summary: Runtime parameters and addon outputs are reused when the interface declares them and appended with the next free FMI value reference otherwise.
date: 2026-12-02
status: implemented
---

# Append missing runtime parameters and addon outputs

## Purpose

The integrator reading the interface contract uses this closed record to see how runtime variables are added without duplicating or renumbering authored declarations; without it, a parameter or addon looks either always synthetic or fixed to a reserved block.

---

**Question:** how does a generated FMU get its runtime parameters and addon outputs?

Landed: `add_runtime_parameters` appends `transport`, `local_address`, `peer_address`, and `failure_strategy` only when the interface does not already declare the name (`src/pyfmi_interop/core/runtime_parameters.py:67`). `addons_for` reuses a declared output or gives `queue_depth` the next free FMI value reference (`src/pyfmi_interop/core/addons.py:47`). Codegen and packaging both call the parameter helper before emission (`src/pyfmi_interop/core/codegen/cpp.py:83`, `src/pyfmi_interop/core/packaging.py:94`), and packaging skips a declared addon (`src/pyfmi_interop/core/packaging.py:346`). The generated `addon_value_reference` tells the facade the chosen value reference, removing the reserved `0x40000000` special case.

- Evidence: `tests/core/test_product_contract.py:170` covers append-if-missing; `:188` and `:292` cover declared-output reuse and next-free allocation.
- Done when: met for the interop facade. The adapter path still omits missing runtime variables and the addon (`IMP-016`) and lacks queue/fill build settings (`IMP-020`).
