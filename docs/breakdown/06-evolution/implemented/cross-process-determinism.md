---
id: IMP-019
type: imp
title: Cross-process determinism
summary: Two independent interpreters generate and package equal input and produce byte-identical FMUs.
date: 2026-12-01
status: implemented
---

# Cross-process determinism

## Purpose

The verifier relying on reproducible artifacts uses this record to see that identity holds across processes, not only within one interpreter; without it, hash-seed or ordering drift passes.

---

**Question:** do two independent processes produce byte-identical generated sources, FMI XML, and `.fmu` from equal input?

Yes. `tests/core/test_product_contract.py::test_cross_process_packaging_is_byte_identical` writes a fixed IR, launches the generator/packager twice in separate subprocesses, and compares the resulting `.fmu` bytes. The packaged archive already fixes entry order, timestamps, and the uuid5 GUID.

- Acceptance: two subprocesses produce equal `.fmu` bytes and the same GUID.
- Evidence: `python -m pytest tests/core/test_product_contract.py::test_cross_process_packaging_is_byte_identical -q`.
- Done when: `TEST-008` cites cross-process evidence.
