# AGENTS

## Vision first (required)

Before you read code, edit files, or plan a change, read the project vision:

**`docs/breakdown/00-intent/intent.md`**

It states why this repository exists, what it commits to, and what it refuses to
become. It is the first document to read, not a reference of last resort.

- Read it in full before making any change to code, tests, docs, or artifacts.
- Judge every proposed change against it. If a change conflicts with the vision,
  its commitments, goals, or non-goals, stop and surface the conflict; do not
  implement it silently.
- If the work shows the long-term direction is wrong, change the vision
  deliberately first, then the code. Never let the repository drift away from
  its stated intent.

## Rules

1. **Don't assume. Surface tradeoffs.** If a contract is ambiguous, stop and say
   so rather than picking a behaviour silently.
2. **Minimum code that solves the problem.** Nothing speculative.
3. **Touch only what you must.** Clean up only your own mess.
4. **Define success criteria and verify.**

## Repository Focus

`pyfmi_interop` turns an interface specification of an FMU — IR JSON or a
`ModelSpec` — into an optimized C++17 realtime runtime and packages the result
as an FMI 2.0 CoSimulation FMU. It is SysML-free.

- The Python layer is a SysML-free build path in `src/pyfmi_interop/core/`
  (public `ModelSpec`/`BuildConfig`, IR, serialization, codegen, build,
  packaging, `compile_model`). It takes IR JSON or a `ModelSpec`, emits C++,
  CMake, and the wire schema, builds the native model, and packages the FMU. It
  is never a runtime endpoint; `.wire` is retained only as a conformance oracle.
- SysML ingestion lives in the separate `pyfmi_sysml` composition layer: it
  loads through `pycps_sysml`, reduces once to a parser-free `Reduction`, maps
  it to `ModelSpec`, and calls the interop generator; interop never parses SysML
  and never re-resolves the export unit.
- FMI header and model-description XML tooling is the allowed edge to
  `pyfmi_interfaces`, a direct-URL dependency: `core/interfaces_bridge.py`
  projects a model onto its reduction and `core/packaging.py` imports the
  renderer lazily. The dependency must not be added to `[build-system].requires`.
- The C++ layer in `src/runtime/` owns the reusable `ModelRuntime` interface,
  the fixed-step scheduler, the wire codec, the serialization backends, the FMI
  facade, and the `Transport` registry; the UDP, TCP, Unix, and ZeroMQ backends
  live in `src/transport/`.
- There is one generated-model path and one FMI facade,
  `src/runtime/src/fmi2_cs_api.cpp`. The generated model owns the typed signal
  members, value-reference accessors, the `user_step` hook, and the factory
  `pyfmi_interop_create_model`. `role=adapter` selects both the sender and
  receiver parts of that same runtime; it is not a second artifact.
- Current state, contracts, and design rationale live in `docs/breakdown/`; the
  code is the source of truth only after the owning leaf has been updated.

## Hard constraints

- **One variable set, two namespaces.** The generated FMI interface owns the
  FMI value references — zero-based, declaration order, parameters included.
  `src/pyfmi_interop/core/ir.py` is the wire and rate projection over the same
  signals: wire field numbers `1..n`, parameters excluded, canonical name
  order. Every wire generator, the builder and the packager read the IR; none
  re-derives wire numbering.
- **One wire contract, one framing authority.** `src/pyfmi_interop/core/wire/`
  and `src/runtime/src/wire.cpp` are the only framing implementations. The
  envelope is version 3: 56 little-endian bytes with the derived model id
  first, magic `PFMI`, lengths, CRCs, and an explicit payload-format tag. Each
  serialization backend has exactly one schema emitter:
  `src/pyfmi_interop/core/serialization/protobuf.py` for the canonical protobuf
  payload (`core/schema.py` is its backwards-compatible facade) and the `packed`
  backend for the packed layout. The Python and C++ codec implementations must
  reproduce the same conformance vectors; neither is a peer endpoint, and no
  protocol-specific branch grows elsewhere.
- **One specification in, artifacts out.** The input is IR JSON or a
  `ModelSpec`. SysML is parsed and reduced to a parser-free `Reduction` once in
  `pyfmi_sysml`, which maps it to a `ModelSpec`; interop never loads a source or
  re-resolves the export unit.
- **Three planes, two registered seams.** Data owns the payload, its format id,
  and wire field numbering; `role` is channel metadata and never enters the
  codec signature or `wire.json`. Channel owns direction
  (`sender`/`receiver`/`adapter`/`none`) and topic identity; peer count and
  endpoint ownership are deployment. Transport owns endpoints and byte
  movement. Only serialization and transport are chosen at run time; one
  emitter per backend and one backend per name — a name that is unknown or
  unavailable is an error, not a fallback. Transport configuration comes only
  from build-time metadata (role, serialization, model-id topic, generated
  parameter lookup) and the FMU parameter interface (`transport`,
  `local_address`, `peer_address`, causality=parameter, variability=fixed,
  initial=exact). The process environment is never read. A missing or empty
  `transport` value for a non-`none` role is an error at
  `fmi2ExitInitializationMode`, never a loopback default. Endpoints stay out of
  SSD/SSP so the SSP remains portable; the SSV parameter set supplies runtime
  values.
- **The generated FMU is the only runtime interface.** An implementing
  application loads a generated sender, receiver, or adapter FMU and speaks the
  wire; this repository ships no Python, C, or C++ runtime client. The Python
  package exports the build contract only: generation, packaging, and the CLI.
- **Wire envelope owns the ZMQ topic; libzmq owns movement.** Modules decide what
  a message is and what guarantee is required; ZMQ decides how bytes move.
  Frame bytes are never interpreted in socket code, and no module may claim a
  delivery property libzmq does not provide. ZMQ is single-frame PUB/SUB: the
  SUB filter is the leading 8-byte model id, `local_address` binds,
  `peer_address` connects, and the adapter uses both. There is no multipart
  topic frame, XSUB/XPUB, or monitor path, and a lossless consumer needs a
  different transport contract, not a stronger claim about PUB.
- **The generated artifact is the unit under test.** Assertions run against the
  emitted C++ source, the per-model CMake build, or the packed `.fmu`, not
  against an intermediate string the writer might not use.
- **Deterministic output.** Equal IR and equal inputs produce byte-identical
  generated sources, FMI XML, and `.fmu` archives. The GUID is the stable uuid5
  from the model name; timestamps and zip order are fixed by packaging.
- **Do not edit generated files by hand.** Change the IR, the generator, or the
  template, then regenerate. A hand edit is overwritten and hides the real
  source of the change. The one exception is the model hook file,
  `model_impl.hpp`, which is write-if-absent and is where model behaviour
  belongs.
- **No model equations, no master algorithm.** The interface specification
  defines the interface, not the equations; `user_step` is the only place model
  behaviour is written, and the runtime is a slave, not a co-simulation master.

## Conventions

- `README.md` is the landing page for users; `AGENTS.md` is for contributors.
- Current state lives in `docs/breakdown/` leaves, in the present tense. There
  is no separate decisions folder or archive in this repository; keep the
  history in the changelog and the leaves current.
- Regenerate every folder `INDEX.md` with `pb registers`; never edit generated
  registers by hand.
- Keep docs aligned with the actual CLI, file layout, and dependency pins.
- Preserve user changes in a dirty worktree; never revert unrelated edits.

## Environment

- Python >= 3.11, CMake >= 3.21, a C++17 compiler, and `ninja`; these build the
  native runtime.
- Native build: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` then
  `cmake --build build`.
- Native tests: `ctest --test-dir build --output-on-failure`.
- Install: `python -m venv .venv && . .venv/bin/activate && pip install -e ".[dev]"`.
- SysML ingestion lives outside this repository: install `pyfmi-sysml` from its
  checkout in a workspace that provides `pycps-sysml`. There is no `[sysml]`
  extra and no `--sysml` flag here.
- Tests: `python -m pytest -m "not slow"`; the default CI gate. Full suite:
  `python -m pytest`; `slow` is an orthogonal qualifier for long native runs.
- Channel matrix: `python -m pytest tests/e2e/test_channel_matrix.py` builds a
  sender and a receiver FMU from one interface and runs the pair over ZMQ; it
  needs the native runtime built with ZeroMQ (`PYFMI_INTEROP_WITH_ZMQ=AUTO` or
  `ON`). An adapter is the same runtime with both sockets, not a separate row.
- Lint: `ruff check src tests`.
- Breakdown checks: `python3 <pb> check --strict --root docs/breakdown` and
  `python3 <pb> node-size --strict --root docs/breakdown`, where `<pb>` is the
  product-breakdown skill's `scripts/pb`.
