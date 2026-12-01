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
`ModelSpec` — into an optimized C++17 realtime runtime, generates the adapter
model that carries its interface on one versioned wire format, and packages the
result as an FMI 2.0 CoSimulation FMU. It is SysML-free.

- The Python layer is a SysML-free build path in `src/pyfmi_interop/core/`
  (public `ModelSpec`/`BuildConfig`, IR, serialization, codegen, build,
  packaging, `compile_model`). It takes IR JSON or a `ModelSpec`, emits C++,
  CMake, the wire schema, and the adapter model, builds the native model, and
  packages the FMU. It is never a runtime endpoint; `.wire` is retained only as
  a conformance oracle.
- SysML ingestion lives in the separate `pyfmi_sysml` composition layer: it
  loads through `pycps_sysml`, reduces once to a parser-free `Reduction`, maps
  it to `ModelSpec`, and calls the interop generator; interop never parses SysML
  and never re-resolves the export unit.
- The C++ layer in `src/runtime/` owns the reusable `ModelRuntime` interface,
  the fixed-step scheduler, the wire codec, the serialization backends, and the
  `Transport` registry; the UDP, TCP, Unix, and ZeroMQ backends live in
  `src/transport/`.
- The generated model owns the typed signal members, value-reference
  accessors, the `user_step` hook, and the factory
  `pyfmi_interop_create_model`. The generated adapter owns only the flow to
  and from the wire: no equations and no `user_step`.
- One FMI facade per artifact: the core emits the interop facade, and the
  adapter takes its facade from the shared FMI interface model and emitters in
  `pyfmi_interfaces`. Both export the same `fmi2*` ABI, so they never share a
  binary.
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
  and `src/runtime/src/wire.cpp` are the only framing implementations. Each
  serialization backend has exactly one schema emitter:
  `src/pyfmi_interop/core/serialization/protobuf.py` for the canonical protobuf
  payload (`core/schema.py` is its backwards-compatible facade) and the `packed`
  backend for the packed layout. The Python and C++ codec implementations must
  reproduce the same conformance vectors; neither is a peer endpoint, and no
  protocol-specific branch grows elsewhere.
- **One specification in, artifacts out.** The input is IR JSON or a
  `ModelSpec`. SysML is parsed and reduced to a parser-free `Reduction` once in
  `pyfmi_sysml`, which calls `generate_adapter` with the resulting
  `ParsedModel`; interop never loads a source or re-resolves the export unit.
  Each artifact owns one FMI facade — the core its interop facade, the adapter
  the `pyfmi_interfaces` generator's — and they never share a binary.
- **Three planes, two registered seams.** Data owns the payload, its format id,
  and wire field numbering; `role` is channel metadata and never enters the
  codec signature or `wire.json`. Channel owns direction
  (`sender`/`receiver`/`adapter`), `BuildConfig.mode` (`fan-out` default,
  `fan-in`), bind ownership, and topic identity. Transport owns endpoints and
  byte movement. Only serialization and transport are chosen at run time; mode
  is baked per artifact, one emitter per backend and one backend per name — a
  name that is unknown or unavailable is an error, not a fallback. Transport
  configuration comes only from build-time metadata (role, mode, serialization,
  model-id topic, generated parameter lookup) and the FMU parameter interface
  (`transport`, `bind_address`, `peer_address`, causality=parameter,
  variability=fixed, initial=exact). The process environment is never read. A
  missing or empty `transport` value for a non-`none` role is an error at
  `fmi2ExitInitializationMode`, never a loopback default. Endpoints stay out of
  SSD/SSP so the SSP remains portable; the SSV parameter set supplies runtime
  values.
- **The generated FMU is the only runtime interface.** An implementing
  application loads a generated sender or receiver FMU and speaks the wire; this
  repository ships no Python, C, or C++ runtime client. The Python package
  exports the build contract only: generation, adapter emission, packaging, and
  the CLI.
- **Wire envelope owns the ZMQ topic; libzmq owns movement.** Modules decide what a message is and what guarantee is required; ZMQ decides how bytes move. Frame bytes are never interpreted in socket code, and no module may claim a delivery property libzmq does not provide. Best-effort fan-out and fan-in are the accepted defaults; the zmq backend executes the bind/connect arrangement from `mode`, and a lossless consumer needs a different transport contract, not a stronger claim about PUB.
- **The generated artifact is the unit under test.** Assertions run against the
  emitted C++ source, the per-model CMake build, or the packed `.fmu`, not
  against an intermediate string the writer might not use.
- **Deterministic output.** Equal IR and equal inputs produce byte-identical
  generated sources, FMI XML, and `.fmu` archives. The GUID is the stable uuid5
  from the model name; timestamps and zip order are fixed by packaging.
- **Do not edit generated files by hand.** Change the IR, the generator, or the
  template, then regenerate. A hand edit is overwritten and hides the real
  source of the change. The one exception is the model hook file —
  `model_impl.hpp` for the interop-owned facade, `<stem>_model.cpp` for the
  generated FMI layer — which is write-if-absent and is where model behaviour
  belongs.
- **No model equations, no master algorithm.** The interface specification
  defines the interface, not the equations; `user_step` is the only place model
  behaviour is written, and
  the runtime is a slave, not a co-simulation master. The adapter model carries
  values and nothing else: no equations, no `user_step`.

## Conventions

- `README.md` is the landing page for users; `AGENTS.md` is for contributors.
- Current state lives in `docs/breakdown/` leaves, in the present tense. Dated
  decisions live in `docs/archive/archive.zip`, read with `pb archive`; never
  add per-layer `decisions/` folders.
- Regenerate `docs/archive/README.md`, `design-choice-log.md`, and
  `traceability-map.md` with `pb registers`; never edit generated registers by
  hand.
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
  checkout in a workspace that provides `pycps-sysml` and `pyfmi-interfaces`.
  There is no `[sysml]` extra and no `--sysml` flag here.
- Tests: `python -m pytest -m "not slow"`; the default CI gate. The `sysml`
  marker stays declared for suites that opt into it. Full suite:
  `python -m pytest`; `slow` is an orthogonal qualifier for long native runs.
- Channel matrix: `python -m pytest tests/e2e/test_channel_matrix.py` builds a
  sender and a receiver FMU from one interface and runs both channel modes; it
  needs the native runtime built with ZeroMQ (`PYFMI_INTEROP_WITH_ZMQ=AUTO` or
  `ON`).
- Lint: `ruff check src tests`.
- Breakdown checks: `python3 <pb> check --strict --root docs/breakdown` and
  `python3 <pb> node-size --strict --root docs/breakdown`, where `<pb>` is the
  product-breakdown skill's `scripts/pb`.
