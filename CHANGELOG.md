# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.8.0] - 2026-12-10

### Fixed

- The published wheel's native runtime was built without ZeroMQ or protobuf:
  the `wheels` workflow only installed `cmake` and `ninja-build`, so the
  shipped `libpyfmi_interop_runtime.a` carried no zmq transport and no
  protobuf wire codec, and `raw` wire mode silently dropped the codec TU that
  defines `encode_wire_payload`/`decode_wire_payload`. Both workflows now
  install `libzmq3-dev`, `libprotobuf-dev`, and `protobuf-compiler`.
- A `receiver` shell now copies the decoded FMI inputs back from the runtime
  after the channel step (`sync_received_inputs`), so `fmi2Get` returns the
  received value instead of the start value. The receiver runtime exposes those
  inputs through `read`; `sender`, `adapter`, and `none` are unchanged. Wire
  identity, direction bytes, `wire.json`, and field numbering are untouched.
- Generated C headers now declare one struct per port with simple field names:
  a `<port>.<field>` FMI name maps to the member `<port>.<field>`, and a bare
  port name maps to the flat port member `<port>.value`. The former single
  `io` struct held dotted field names (`double command.demand;`), which is not
  valid C and did not match the shell's `instance->io.command.demand`. FMI
  variable names, value references, wire ids, and the model identifier are
  unchanged.

### Changed

- Aligned to the `pyfmi_interfaces` single-component `Reduction` API:
  `Reduction(component=..., identity=ExportIdentity(model_name=...))` replaces
  the plural `components`/`system`/`direct` fields, and `generate_c_runtime`
  no longer takes `component=`. The bridge, packaging, and codegen call sites
  follow the new signatures; the generated source stem is now
  `<package>_<component>` (the model name twice) while the FMI model
  identifier, shared-library name, and `modelDescription.xml` are unchanged.
- FMI 2.0 `modelDescription.xml` is now produced through `pyfmi_interfaces`:
  `core/interfaces_bridge.py` projects one interop model onto its single
  component reduction, and `core/packaging.py` renders it lazily. The
  `pyfmi-interfaces` release wheel is a direct-URL dependency; the hand-rolled
  XML writer is gone, while the deterministic archive layout remains local.
- One build path: IR JSON or `ModelSpec` plus `BuildConfig` emits one generated
  C++17 model, builds it, and packages an FMI 2.0 CoSimulation FMU. The former
  separate adapter module and its external FMI dependency are removed;
  `role=adapter` is the sender and receiver composition of the same runtime
  with one FMI facade.
- `BuildConfig` no longer carries a channel-topology field or a name prefix:
  `serialization`, `role`, `queue`, `queue_capacity`, and `fill` remain. Role
  still derives from causality and an override narrows only.
- Wire version 3: a 56-byte little-endian envelope with the derived model id
  first as the ZMQ subscription topic, magic `PFMI`, version 3, header size 56,
  instance, sequence, timestamp, payload length and CRC, payload format, flags,
  reserved, and header CRC over `[0, 52)`.
- ZMQ is single-frame PUB/SUB: the SUB filter is the leading 8-byte model id,
  `local_address` binds and `peer_address` connects, and the adapter uses both.
  There is no multipart topic frame, XSUB/XPUB, or monitor path.
-   Queue, fill, failure strategy, and the `queue_depth` addon are implemented in
  the single FMI facade for sender, receiver, and adapter.
- Pinned `pyfmi-interfaces` to its v0.7.0 release wheel; the tests and wheels
  workflows install the same URL.

### Removed

- Breaking: the FMU parameter `bind_address` is now `local_address`; the public
  parameter name no longer exposes the old spelling, and `peer_address` is
  unchanged.
- The Python runtime client (`pyfmi_interop.transport`, `zmq_reference`) is
  gone. The runtime interface is the generated FMU and its parameters, Python
  is build-time only, and the top-level exports shrink to the build contract.
- Breaking: the `psysml2` artifact marker is gone. `FMI_LAYER` is no longer
  exported, `fmi_layer` is no longer written to `model.json` or `wire.json`,
  and old adapter manifests load without it. The unused `sysml` pytest marker
  is also removed.

## [0.7.0] - 2026-11-24

### Changed (breaking)

- `pyfmi_interop` emits from an interface specification instead of SysML: its
  input is IR JSON or a `ModelSpec`, and it emits the realtime model, the
  adapter, and the FMU. SysML ingestion, the parse-once `ParsedModel`
  hand-off, export selection, package includes, and the `PyfmiInterop`
  vocabulary moved to `pyfmi-sysml`.
- The adapter's FMI interface, headers, and model description came from a
  shared interface package. One FMI facade per artifact, and `generate_model` no
  longer takes `fmi_layer`.
- The Python layer is a SysML-free `core/` (`spec`, IR, timing, wire,
  serialization, codegen, builder, packaging, `compile_model`); the adapter
  model moved verbatim to `pyfmi_interop.core.adapter` and is exported from
  `pyfmi_interop.core`.
- The CLI drops `--sysml`, `--include`, `--step-size`, and `--name`, and the
  `[sysml]` extra and every SysML test are gone.
- Native sources live under `src/`: `runtime/` is `src/runtime/`,
  `transport/` is `src/transport/`, and the vendored FMI headers are
  `3rd_party/fmi2/`. Examples are in `examples/core/` and tests in
  `tests/core/`; the default gate is `pytest -m "not sysml"`.
- The adapter asked that shared package for a model description with
  `include_default_experiment=False`; no XML post-processing stripped it. The
  shared type map and string capacity replaced a second copy.

### Added

- Public adapter API in `pyfmi_interop.core`: `write_adapter_tree` writes the
  complete tree, `require_fmi_layer` returns the emitter set, and
  `select_component` delegates to the shared interface package. `FMI_LAYER`
  names the manifest marker.
- `core/attributes.py` owns timing spelling, period and step precedence, the
  1 kHz default, the FMI type and causality maps, string capacity, identifier
  sanitizing and signal projection, from plain values only.
- Unix datagram transport (`AF_UNIX`, `SOCK_DGRAM`) alongside loopback, UDP,
  and TCP; one datagram is one wire frame.
- Public `pyfmi_interop.core` contract: `ModelSpec` (the interface),
  `BuildConfig` (serialization, role, prefix), `Compilation`, and
  `compile_model` for generate-build-package in one call. `generate_model`,
  `build_model`, and `package_fmu` are the individual stages.
- SysML-free `examples/core/compile_model.py`, which drives `ModelSpec`
  through `compile_model`.

### Removed

- The `sysml/` subpackage, the `psysml2` compatibility module, and the
  `definitions` facade (`interop_definitions`, `load_with_interop`).
- The private compatibility re-exports on `core.adapter` and the
  `DefaultExperiment` regex helper.

### Fixed

- Fixed-causality parameters stay writable until initialization ends, matching
  the FMI 2.0 state machine.
- The invalid `Topic :: Scientific/Engineering :: Simulation` classifier no
  longer blocks metadata generation; the valid parent classifier is used.

## [0.5.0] - 2026-11-20

### Breaking

- `model_id` uses the `pyfmi_interop.model-id.v2` hash domain: the digest is the
  model name plus the wire signals ordered by `(value_reference, name)`, with no
  step size and no parameters. Timing and deployment configuration no longer
  move the identity, and peers built against v1 identities must be rebuilt.

### Added

- Adapter generation on the `pyfmi_sysml2` FMI layer: `generate_model` accepts
  `fmi_layer="psysml2"` with `sysml_source=`, and the new
  `pyfmi_interop.psysml2` module takes the FMI 2.0 C interface, headers, and
  `modelDescription.xml` from the shared SysML-to-FMI generator while this
  repository supplies the five model hooks and owns the wire plane. The
  default `interop` layer still renders its own facade.
- Deployment parameters as FMI variables (`causality="parameter"`,
  `variability="fixed"`) with authored defaults, bound by the master before
  `fmi2EnterInitializationMode`; the transport is opened there from
  `transport`, `bind_address`, `peer_address`, `queue_depth`, and `deadline_s`,
  per instance. An unknown transport value fails initialization with the
  accepted values, a write after initialization is rejected, and the
  `PYFMI_INTEROP_TRANSPORT*` environment variables remain only as a fallback
  for a model that declares no parameter interface.
- `package_fmu` accepts `model_description`, `model_json`, `model_name`,
  `extra_entries`, and `include_schema`, so an external FMI generator can inject
  its document and schemas while the packager still fixes archive layout,
  timestamps, and order.
- `Serialization` backends may supply their own payload identity
  (`payload_message`, `proto_package`), an external proto tree, and the CMake
  additions their target needs (`cmake_proto_sources`,
  `cmake_proto_import_roots`, `cmake_include_dirs`, `cmake_link_libraries`).
  Codegen accepts any registered backend name; `packed` and `protobuf` still
  generate byte-identical output.

### Changed

- FMI value references and wire field numbers are separate namespaces: FMI
  value references are zero-based in declaration order, parameters included,
  while wire fields are `1..n` over inputs and outputs in canonical signal-name
  order. Adding a parameter no longer renumbers the wire.
- Adapters are step-free: `ModelDefinition.step_size_s` is optional and an
  adapter validates its declared rates against the slowest one. Step size
  leaves the wire identity, the model description (`DefaultExperiment` is
  emitted only for realtime models), and the build inputs; parameters change
  from `variability="tunable"` to `"fixed"`.
- Timing and transport metadata are ordinary typed attributes; the retired
  `pyssp_*` control spelling is no longer read. On a port definition the
  attribute must be typed by a dialect container marker such as an
  `attribute def` specializing `ParameterSet` so the FMI reduction skips it,
  while on a part definition any resolved `attribute def` suffices.
- `pycps-sysml2` and `pyfmi-sysml2` in the `sysml` extra pin the v0.3.0 wheels.
- Canonical wire order is now stated as signal-name order: ports may be
  reordered in SysML without renumbering the wire, and an SSP connector binds
  variable names, not value references. The assignment already sorted by name;
  the architecture and intent text said `component_interface` order.

### Fixed

- `pyfmi_interop_wire_add_proto` compiled an imported proto at its basename, so
  a proto under a nested directory emitted headers at the wrong path, and the
  consumer target carried no compile-order edge to protoc. An external proto
  tree now builds in one cold pass.

## [0.4.0] - 2026-11-19

### Added

- Serialization registry with `protobuf` (canonical), `packed` (deterministic
  little-endian, no third-party dependency, generated C++ codec), and `opaque`
  (format id 0, passthrough) backends; `generate --serialization` and the `serializations`
  CLI verb; only the selected backend's schema artifacts are bundled, and
  `resources/transport.json` documents the default transport and endpoint keys.
- Part-definition message naming with collision-checked identifier
  sanitization (`out.value[0]` -> `out_value_0`), one scalar field per array
  element, per-field `wire` direction metadata (inverse of FMI causality), and
  `format`/`format_id` in `wire.json`.
- Generated `publish`/`consume` now copy real signal values in the wire
  direction instead of only carrying the step time, and the interface role
  (`sender`/`receiver`/`adapter`/`none`) is derived and exposed in
  `model.json`/`wire.json`, with a narrowing-only `--role` override.
- Wire version 2: 56-byte header with an explicit `payload_format` tag,
  zero-required flags/reserved fields, and distinct decode errors for both.

## [0.3.0] - 2026-11-19

First wire-only release. This is a breaking release: everything that bound the
model interface to a protocol is gone, and the wire envelope is the only
contract.

### Breaking

- Remove the adapter catalogue, `TransportBinding`/`bindings`, and adapter
  names; `pyfmi-interop` no longer accepts an adapter. Model JSON that still
  carries `bindings` loads and ignores the field.
- Remove `third_party/{OpenRTI,DCPLib,ED247_LIBRARY}` and the protocol-submodule
  build integration that depended on them: the HLA, DCP, ED-247, DIS, and ROS 2
  adapter stubs, `AdapterDependency`, `vcpkg_features()`, `adapter_manifest()`,
  and the `adapters` CLI verb. Transport, medium, and discovery belong outside
  this repository.
- The unreleased adapter and submodule work from the pre-0.3.0 line is removed
  before this release; it never shipped.

### Added

- Versioned 48-byte wire envelope (`pyfmi_interop.wire`): little-endian magic
  (`PFMI`), wire version, header size, derived 8-byte model id, instance,
  sequence, nanosecond timestamp, payload length, payload CRC32, and header
  CRC32 around an opaque protobuf payload. `encode`/`decode`/`model_id` with a
  typed `WireError` taxonomy, the exact byte layout, and golden frames in
  `docs/wire.md`.
- Deterministic model-id derivation: the first 8 bytes of SHA-256 over the
  domain separator, the model name, the step size, and the signal records
  ordered by `(value_reference, name)`; the C++ end reproduces the Python
  vectors.
- Schema bundle shipped inside every packaged FMU: `<Model>.proto` (proto3,
  payload fields numbered by IR `value_reference`) and `wire.json` (format
  version, model id, step size, signals, rate groups), both deterministic and
  emitted next to the binary. The `schema` CLI verb writes the bundle from a
  `model.json`; `ProjectionError` fails packaging instead of dropping a signal.
- C++ end of the wire envelope in `runtime/src/wire.cpp`: packed little-endian
  header, CRC32/ISO-HDLC, and a portable SHA-256 model id that matches the
  Python vectors. `encode_frame`/`decode_frame` return typed `ErrorCode`
  failures mirroring the Python `WireError` taxonomy.
- `PYFMI_INTEROP_WIRE` string option (`protobuf` or `raw`) in
  `cmake/wire.cmake`, exposed as the `PYFMI_INTEROP_WIRE_MODE` cache variable,
  target property, and compile definition. It defaults to `protobuf` when
  libprotobuf and `protoc` are found, otherwise `raw`.
- Generated models emit `<Model>.proto`, `wire.json`, and `model_wire.cpp`. In
  `protobuf` mode the project compiles its schema with `protoc`, maps signal
  values to and from `<Model>Payload` through the protobuf reflection API, and
  builds a `wire_conformance` executable whose frames are byte-identical to
  Python `wire.encode`.
- CLI `transports` verb listing the byte transport names, plus Python/C++
  conformance tests that cover the golden frames, round-trip, CRC, version,
  truncation, trailing-byte failures, and frame byte identity in both wire
  modes.
- IR field-id contract: value references are wire field ids assigned once and
  append-only (`0` reserved); `DataType` and `Direction` keep stable JSON
  strings with frozen protobuf enum numbers (`0` = wire unspecified); string
  signals carry a positive capacity; `unit is None` means unspecified and
  `unit == ""` means dimensionless.

### Changed

- The wheel is a platform wheel carrying the prebuilt static runtime; the
  native runtime must be built before `python -m build`.

## [0.2.0] - 2026-11-19

### Changed

- Renamed the project from `pyfmi-distributed` to `pyfmi-interop`: the Python
  module is now `pyfmi_interop`, the C++ namespace and include directory are
  `pyfmi_interop`, the CLI is `pyfmi-interop`, and CMake targets and options are
  `pyfmi_interop_*` and `PYFMI_INTEROP_*`.

### Breaking

- Environment variables `PYFMI_DIST_*` are now `PYFMI_INTEROP_*`; there are no
  compatibility aliases or fallbacks.
- The C ABI factory is now `pyfmi_interop_create_model` /
  `pyfmi_interop_destroy_model`.
- C++ includes move from `pyfmi_distributed/runtime/...` to
  `pyfmi_interop/runtime/...`.
- The `pyfmi_distributed` Python module and the `pyfmi-distributed`
  distribution/CLI names are removed without shims.
