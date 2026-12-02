---
id: TEST-008
type: test
title: Artifact determinism and inspection
summary: Verifies equal-input byte identity, the stable GUID, and packaged-FMU inspection.
date: 2026-12-02
status: current
---

# Artifact determinism and inspection

## Purpose

The verifier receiving a packaged FMU uses this leaf to run the determinism and inspection checks; without it, a package is trusted on its filename alone.

---

Evidence status: covered. `tests/core/test_product_contract.py::test_cross_process_packaging_is_byte_identical` compares archives across interpreters, equal-input generation and packaging are pinned by `test_generation_and_packaging_are_byte_deterministic_with_delivery`, `tests/core/test_codegen.py`, and `tests/core/test_packaging.py`, and `tests/e2e/test_external_fmu_loader.py` reads the archive with FMPy.

1. Equal IR and equal build inputs produce byte-identical generated sources and archives (`CP-004`).
2. The GUID is the stable uuid5 of the model name and does not vary between runs.
3. The archive opens in an external FMI 2.0 host without the build tree; the binary is found under `binaries/<platform>/`.
4. `modelDescription.xml` variables match the interface with no duplicates; parameters are not payload, and addons are extra and off-wire (`INFO-004`, `TEST-006`). FMI-required start values and `initial` attributes are present, and calculated outputs appear in `InitialUnknowns`.
5. The packaged resources name the interface and the selected serialization.
6. A changed wire interface changes identity deterministically; a changed parameter that does not shift a wire reference does not (`INFO-003`).

The failure condition is two runs from equal inputs that differ, or a package whose declared variables cannot be read without the build tree.
