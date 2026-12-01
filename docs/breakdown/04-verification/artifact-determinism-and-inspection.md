---
id: TEST-008
type: test
title: Artifact determinism and inspection
summary: Verifies CP-004 equal-input byte identity, stable GUID, and packaged-FMU inspection.
date: 2026-12-01
status: current
---

# Artifact determinism and inspection

## Purpose

The verifier receiving a packaged FMU uses this leaf to run the `CP-004` determinism and inspection checks; without it, a package is trusted on its filename alone.

---

Evidence status: covered. Equal-input byte identity, the stable GUID, FMI validity, and packaged inspection are covered in one process and across independent interpreters via `tests/core/test_product_contract.py::test_cross_process_packaging_is_byte_identical`.

1. Equal IR and equal build inputs produce byte-identical generated sources and archives (`tests/core/test_product_contract.py:384`, `tests/core/test_codegen.py:65`, `tests/core/test_packaging.py:113`; cross-process comparison in `test_cross_process_packaging_is_byte_identical`).
2. The GUID is the stable uuid5 of the model name and does not vary between runs (`tests/core/test_wire.py:127`).
3. The archive opens on another supported host and carries no build tree (`tests/core/test_packaging.py:58`, `:343`).
4. `modelDescription.xml` variables match the interface with no duplicates; parameters are not payload, and addons are extra and off-wire (`tests/core/test_packaging.py:120`, `tests/core/test_product_contract.py:242`).
5. The packaged resources name the interface and the selected serialization, and inspection reports them (`tests/core/test_packaging.py:81`, `:203`).
6. A FMI validator accepts the document, and a changed interface changes identity deterministically (`tests/core/test_packaging.py:120`, `tests/core/test_product_contract.py:165`).

The failure condition is two runs from equal inputs that differ, or a package whose declared variables cannot be read without the build tree.
