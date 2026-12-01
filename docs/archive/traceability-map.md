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
- **ID-005** — State: `00-intent/intent.md` (Intent) · Artifacts: `AGENTS.md`, `docs/architecture.md`, `docs/breakdown/00-intent/intent.md`, `docs/breakdown/02-architecture/layers.md`, `docs/breakdown/02-architecture/ir.md`, `docs/breakdown/02-architecture/codegen.md`, `src/pyfmi_interop/core/__init__.py`, `src/pyfmi_interop/core/spec.py`, `src/pyfmi_interop/core/pipeline.py`, `src/pyfmi_interop/sysml/parse.py`, `src/pyfmi_interop/sysml/generate.py`
- **ID-007** — State: `00-intent/intent.md` (Intent) · Artifacts: `AGENTS.md`, `docs/breakdown/00-intent/intent.md`, `docs/breakdown/02-architecture/layers.md`, `docs/breakdown/06-evolution/implemented/extract-pyssp-sysml-definitions.md`, `docs/breakdown/06-evolution/implemented/rename-pyfmi-sysml2-to-pyfmi-interfaces.md`, `docs/breakdown/06-evolution/implemented/extract-pyfmi-sysml-from-interop.md`, `docs/breakdown/06-evolution/implemented/make-pyfmi-interfaces-parser-free.md`
- **ID-010** — State: `03-implementation/transport.md` (Transport runtime) · Artifacts: `src/runtime/src/fmi2_cs_api.cpp`, `src/pyfmi_interop/core/adapter_render.py`, `src/pyfmi_interop/core/packaging.py`, `src/transport/src/zmq_transport.cpp`, `src/transport/src/transport_uri.cpp`, `docs/breakdown/00-intent/intent.md`, `docs/breakdown/01-product/byte-transport-contract.md`, `docs/breakdown/03-implementation/transport.md`, `docs/wire.md`

### Architecture

- **ID-006** — State: `02-architecture/layers.md` (Layer and module map) · Artifacts: `src/pyfmi_interop/sysml/parse.py`, `src/pyfmi_interop/sysml/adapter.py`, `src/pyfmi_interop/sysml/generate.py`, `tests/sysml/test_psysml2_layer.py`, `pyproject.toml`
- **ID-008** — State: `02-architecture/ir.md` (Specification and execution IR) · Artifacts: `src/pyfmi_interop/core/adapter.py`, `src/pyfmi_interop/core/adapter_model.py`, `src/pyfmi_interop/core/adapter_render.py`, `docs/breakdown/02-architecture/layers.md`, `docs/breakdown/02-architecture/ir.md`
- **ID-009** — State: `02-architecture/attribute-semantics.md` (Attribute semantics) · Artifacts: `src/pyfmi_interop/core/adapter.py`, `src/pyfmi_interop/core/adapter_model.py`, `src/pyfmi_interop/core/adapter_render.py`, `src/pyfmi_interop/core/attributes.py`, `src/pyfmi_interop/core/__init__.py`, `docs/breakdown/02-architecture/attribute-semantics.md`, `docs/breakdown/02-architecture/layers.md`, `docs/breakdown/03-implementation/fmi-facade.md`
