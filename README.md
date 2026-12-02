# pyfmi_interop

`pyfmi_interop` owns bytes only: it takes a model interface and puts it on one
versioned wire format, with the generated FMU as its only runtime interface. The
canonical payload is protobuf; the framing around it — length, CRC32, and format
version — is this repository's own contract. The project does not interpret the
model it carries.

## Architecture

```text
Interface specification (IR JSON / ModelSpec)
        ▼
BuildConfig — data, role, and delivery choices
        │  core/codegen/ — typed signals, model id, user_step, factory
        ▼
Generated C++17 model + per-model CMakeLists.txt
        │  core/builder.py — CMake
        ▼
Static runtime + model library
        │  core/packaging.py — FMI 2.0 modelDescription.xml via pyfmi_interfaces
        │                      + deterministic zip
        ▼
FMI 2.0 CoSimulation .fmu
```

There is one build path and one FMI facade (`src/runtime/src/fmi2_cs_api.cpp`).
`role=adapter` is the sender and receiver parts of the same runtime, not a second
artifact or a second facade. Each frame has a 56-byte header whose first eight
bytes are the derived model id, followed by magic, version, lengths, CRCs, and
the payload-format tag; the model id becomes the ZeroMQ topic.

The Python layer is SysML-free and lives in `core/`. It holds `spec.py`
(`ModelSpec`, `BuildConfig`), `ir.py`, `timing.py`, `attributes.py`, `roles.py`
(role derivation), `delivery.py` (queue and fill), `addons.py`, `runtime_parameters.py`,
`wire/`, `serialization/`, `codegen/`, `builder.py`, `packaging.py`,
`interfaces_bridge.py`, and `pipeline.py`; `cli.py` sits at the package root.
`core/serialization/` is the payload seam: `protobuf` (canonical) and `packed`
(deterministic little-endian, dependency-free); `opaque` is a known backend that
emits only `wire.json` and no codec, and is unsupported for a runtime wire role.
Unknown names fail. SysML
ingestion lives in `pyfmi_sysml`.

The C++ layer in `src/runtime/` owns the `ModelRuntime` interface, the fixed-step
realtime scheduler, the wire codec, the delivery decisions, and the types it
shares with the Python build path; `src/transport/` holds the UDP, TCP, Unix
datagram, and ZeroMQ backends. Python is build-time only: the runtime interface
is the generated FMU and its parameters.

`BuildConfig` carries the generation choices:

- `serialization` — `protobuf` (default) or `packed`; `opaque` is known but
  unsupported.
- `role` — `None` derives from causality, or narrows to `sender`, `receiver`,
  `adapter`, or `none`.
- `queue` — `latest` (default), `fifo-drop-oldest`, `fifo-drop-newest`, or
  `fifo-error`.
- `queue_capacity` — FIFO bound, default `16`.
- `fill` — `last-valid` (default), `null`, `start`, or `error`.

Role is derived from causality: inputs only is a sender, outputs only a
receiver, both an adapter, and parameters only `none`. An override may narrow the
role, never widen it. Peer count and endpoints are deployment, not a build
choice.

Delivery is the receiver and sender policy baked into the artifact. A `latest`
receiver applies the newest frame each step; a FIFO receiver applies one oldest
frame per step and drops oldest, drops newest, or fails when full. A sender sends
once per step. With no new frame or set-value call, `fill` decides the value:
hold (`last-valid`), NaN/0/false/empty (`null`), the declared start (`start`), or
a failed step (`error`). A queue receiver or adapter also exposes `queue_depth`;
it is an off-wire addon appended after the runtime parameters, or reuses a
declared output.

FMI value references and wire fields are separate namespaces. FMI references are
zero-based in declaration order with parameters included. The four runtime
parameters are appended only when the interface omits them. Wire fields are `1..n`
over INPUT/OUTPUT signals in canonical name order, parameters excluded. The v3
model id hashes the model name plus each wire signal's name, direction, FMI
value reference, and type; it becomes the 16-hex ZMQ topic.

`failure_strategy` is the one runtime policy parameter: `best-effort` (default)
or `strict`. It applies to every runtime error class; fatal classes always fail,
and recoverable classes follow the selected strategy.

## Install

Requirements: Python 3.11 or newer, CMake 3.21 or newer, a C++17
compiler, and Ninja (the commands below select the Ninja generator). The
optional native `zmq` transport needs the libzmq development package; CMake
detects it automatically, `-DPYFMI_INTEROP_WITH_ZMQ=ON` requires it, and
`-DPYFMI_INTEROP_WITH_ZMQ=OFF` disables it. An FMU built with `zmq` needs the
libzmq runtime on the machine that loads it.

From a checkout, build the native runtime first, then install the Python
package in editable mode:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build

python -m venv .venv
. .venv/bin/activate
pip install -e ".[dev]"
```

The wheel carries the static runtime
`_runtime/libpyfmi_interop_runtime.a`, the transport archive
`_runtime/libpyfmi_interop_transport.a`, the public headers under
`_runtime/include/`, and the shared CMake module `_runtime/cmake/wire.cmake`.
Both native archives must exist before the wheel is built. An editable install
does not require them, but generated models have no runtime to link until
`build/runtime/` holds the archives.

The package depends on `pyfmi-interfaces` for FMI header and
`modelDescription.xml` tooling, and has no `[sysml]` extra. SysML ingestion is
installed with `pyfmi-sysml` from its own checkout.

## Quickstart

Build a `ModelSpec` by hand and compile it in one call, from the repository root:

```bash
python examples/core/compile_model.py --out /tmp/pyfmi_core_demo
```

The same pipeline starts from IR JSON through the CLI:

```bash
pyfmi-interop transports
pyfmi-interop serializations
pyfmi-interop generate --model-json model.json --out build/model
pyfmi-interop build build/model
```

A SysML v2 source is ingested by the separate `pyfmi_sysml` composition layer,
which parses once, maps the reduction to a `ModelSpec`, and calls the interop
generator. See the `pyfmi_sysml` documentation and examples for the
source-to-artifact chain.

## Composition layer

`pyfmi_sysml` owns the SysML reader (`pycps_sysml`), the parser-free
`Reduction` hand-off, export selection, the conditional `PyfmiInterop` include,
`includes=` package roots, and the `pyfmi-sysml` command line. The interop
surface itself never parses SysML and never re-resolves an export unit; the
`pyfmi-interop` CLI consumes IR JSON only and has no `--sysml`, `--include`, or
`--step-size` option.

Deployment parameters are initialization configuration: members are FMI
`causality="parameter"`, `variability="fixed"`, and never wire fields. Runtime
behaviour belongs in `in` ports (FMI `causality="input"`), not parameters.

## Wire format

- **Payload:** protobuf is the canonical schema for the model interface and the
  sample values; `packed` is a deterministic little-endian alternative.
  Protobuf fields use the wire fields (`1..n` over INPUT/OUTPUT canonical name
  order); the packed layout concatenates signals in FMI value-reference order.
  `opaque` is known but unsupported for a generated backend; format `0` remains
  the raw-byte tag.
- **Framing (v3):** every message has a 56-byte header with the derived model id
  first, CRC32 checks, and an explicit `payload_format` tag (`0` opaque,
  `1` protobuf, `2` packed). Framing is the only layer this repository defines
  beyond the payload.
- **Model id:** the v3 digest covers the model name and every wire signal's
  name, direction, FMI value reference, and data type. Parameters are excluded;
  rates, units, capacities, and start values do not move it.
- **Ends:** the Python codec is the conformance oracle and the C++ runtime the
  runtime end; both reproduce one set of conformance byte vectors, and the FMU
  is the only runtime interface.
- **Non-goals:** protocol bindings, radio or medium models, time management,
  mission coordination, the federation-endpoint role, and a protocol-adapter
  catalogue.

## Development

```bash
cmake --build build
ctest --test-dir build --output-on-failure
ruff check src tests
python -m pytest -m "not slow"
```

The default gate is `python -m pytest -m "not slow"`. See
`docs/breakdown/04-verification/` for the test ladder and
`AGENTS.md` for the contributor rules.

## Documentation

- `docs/architecture.md` — planes, namespaces, data flow, and realtime design.
- `docs/wire.md` — envelope layout, model id, CRC32, and the schema bundle.
- `docs/usage.md` — install, generate, build, package, and CLI reference.
- `docs/breakdown/README.md` — current-state product breakdown.
- `examples/README.md` — checked-in core example.
