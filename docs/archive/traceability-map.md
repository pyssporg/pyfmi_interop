<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->

# Traceability Map

Generated from record front-matter: each decision names the leaf that
holds its outcome (`state:`). The breakdown never references a record —
the leaf is the source of truth; the record is how the state got there.

### Intent

- **ID-001** — State: `00-intent/intent.md` (Intent) · Artifacts: `README.md`, `docs/breakdown/00-intent/intent.md`, `docs/breakdown/README.md`, `docs/breakdown/01-product/byte-transport-contract.md`
- **ID-002** — State: `00-intent/intent.md` (Intent) · Artifacts: `AGENTS.md`, `docs/architecture.md`, `docs/breakdown/00-intent/intent.md`
- **ID-003** — State: `00-intent/intent.md` (Intent) · Artifacts: `AGENTS.md`, `docs/architecture.md`, `docs/breakdown/00-intent/intent.md`, `src/pyfmi_interop/psysml2.py`
- **ID-004** — State: `00-intent/intent.md` (Intent) · Artifacts: `src/pyfmi_interop/wire/codec.py`, `src/pyfmi_interop/ir.py`, `src/pyfmi_interop/psysml2.py`, `runtime/src/wire.cpp`, `docs/wire.md`
- **ID-005** — State: `00-intent/intent.md` (Intent) · Artifacts: `AGENTS.md`, `docs/architecture.md`, `docs/breakdown/00-intent/intent.md`, `src/pyfmi_interop/core/__init__.py`, `src/pyfmi_interop/core/spec.py`, `src/pyfmi_interop/core/pipeline.py`, `src/pyfmi_interop/sysml/parse.py`, `src/pyfmi_interop/sysml/generate.py`
- **ID-007** — State: `00-intent/intent.md` (Intent) · Artifacts: `AGENTS.md`, `docs/breakdown/00-intent/intent.md`, `docs/breakdown/06-evolution/implemented/extract-pyssp-sysml-definitions.md`, `docs/breakdown/06-evolution/implemented/rename-pyfmi-sysml2-to-pyfmi-interfaces.md`, `docs/breakdown/06-evolution/implemented/extract-pyfmi-sysml-from-interop.md`, `docs/breakdown/06-evolution/implemented/make-pyfmi-interfaces-parser-free.md`
- **ID-010** — State: `01-product/transport-interface.md` (Transport interface) · Artifacts: `src/runtime/src/fmi2_cs_api.cpp`, `src/pyfmi_interop/core/adapter_render.py`, `src/pyfmi_interop/core/packaging.py`, `src/transport/src/zmq_transport.cpp`, `src/transport/src/transport_uri.cpp`, `docs/breakdown/00-intent/intent.md`, `docs/breakdown/01-product/use-cases/byte-transport-contract.md`, `docs/wire.md`

### Architecture

- **ID-006** — State: `06-evolution/implemented/extract-pyfmi-sysml-from-interop.md` (Extract pyfmi_sysml from the interop sysml boundary) · Artifacts: `src/pyfmi_interop/sysml/parse.py`, `src/pyfmi_interop/sysml/adapter.py`, `src/pyfmi_interop/sysml/generate.py`, `tests/sysml/test_psysml2_layer.py`, `pyproject.toml`
- **ID-008** — State: `01-product/use-cases/artifact-contract.md` (Use case: inspect a packaged FMU) · Artifacts: `src/pyfmi_interop/core/adapter.py`, `src/pyfmi_interop/core/adapter_model.py`, `src/pyfmi_interop/core/adapter_render.py`
- **ID-009** — State: `06-evolution/implemented/make-pyfmi-interfaces-parser-free.md` (Make pyfmi_interfaces parser-free and drop interop's SysML surface) · Artifacts: `src/pyfmi_interop/core/adapter.py`, `src/pyfmi_interop/core/adapter_model.py`, `src/pyfmi_interop/core/adapter_render.py`, `src/pyfmi_interop/core/attributes.py`, `src/pyfmi_interop/core/__init__.py`
