# Usage

`pyfmi-interop` turns an interface specification — IR JSON or a `ModelSpec` —
into generated C++17 sources, builds them with CMake, and packages the result as
an FMI 2.0 CoSimulation FMU. It is SysML-free; SysML ingestion is the separate
`pyfmi-sysml` composition layer.

## Install

Build the native runtime before installing the Python package. The optional
native `zmq` transport needs the libzmq development package; CMake enables it
when found (`PYFMI_INTEROP_WITH_ZMQ=AUTO`), `ON` requires it, and `OFF`
disables it. `ZMQ_ROOT` points CMake at a non-system libzmq prefix. An FMU
built with `zmq` needs the libzmq runtime on the machine that loads it.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build

python -m venv .venv
. .venv/bin/activate
pip install -e ".[dev]"
```

A wheel install replaces the editable step with
`pip install pyfmi_interop-<version>-py3-none-<platform>.whl`. The wheel
carries the prebuilt static runtime and transport archives plus the public
headers and `wire.cmake`; it cannot be built without the native archives in
`build/runtime/`.

The package depends on `pyfmi-interfaces` for FMI header and
`modelDescription.xml` tooling, and has no `[sysml]` extra: SysML ingestion,
its dialect packages, and the vocabulary are installed with `pyfmi-sysml` from
its own checkout.

## Inputs

`generate` accepts an IR JSON file through `--model-json`; that is the only CLI
input.

- **IR JSON** — the canonical `ModelDefinition` JSON, as written by
  `core/ir.py` and emitted as `<out>/model.json` next to every generated model.
  `model.json` is the internal build manifest, not a separate public schema; it
  carries the same fields the generator consumes, so it is the direct path for
  tests and for tools that build the IR themselves.
- **SysML v2** — ingested by `pyfmi_sysml`, which parses once, maps the
  parser-free reduction to a `ModelSpec`, and calls the interop generator. The
  CLI here has no `--sysml`, `--include`, or `--step-size`.

`examples/core/compile_model.py` drives the `ModelSpec` pipeline from Python.

`inspect` and `schema` take IR JSON only. Generate writes the IR to
`<out>/model.json`; inspect that file to validate the model and see the
resolved signal table:

```bash
pyfmi-interop inspect --model-json build/actuator_link/model.json
```

## Python API

The public core contract is `ModelSpec` (the interface) plus `BuildConfig`. The
config carries the generation choices; it has no model content:

| Field | Default | Meaning |
| --- | --- | --- |
| `serialization` | `protobuf` | payload backend: `protobuf` or `packed`; `opaque` is known but unsupported |
| `role` | `None` | derives from causality, or narrows to `sender`, `receiver`, `adapter`, or `none` |
| `queue` | `latest` | receiver path: `latest`, `fifo-drop-oldest`, `fifo-drop-newest`, or `fifo-error` |
| `queue_capacity` | `16` | FIFO bound; `0` is allowed only for `latest` |
| `fill` | `last-valid` | gap behavior: `last-valid`, `null`, `start`, or `error` |

`compile_model` runs generate, build, and package in one call;
`generate_model`, `build_model`, and `package_fmu` are the stages:

```python
from pyfmi_interop.core import BuildConfig, ModelSpec, compile_model

spec = ModelSpec(name="demo", signals=(...), step_size_s=0.001)
result = compile_model(
    spec,
    "build/demo",
    config=BuildConfig(
        serialization="packed",
        queue="fifo-drop-oldest",
        queue_capacity=8,
        fill="last-valid",
    ),
)
```

The interface role is derived from causality: `sender` for inputs only,
`receiver` for outputs only, `adapter` for both, and `none` for parameters only.
An adapter is the sender and receiver parts of the same runtime, not a second
artifact. `role` may narrow the derived role; a role that needs a causality the
interface does not carry is refused. Peer count and endpoints are deployment,
not a build choice.

`BuildConfig.queue`, `queue_capacity`, and `fill` select the delivery policy.
A `latest` receiver applies the newest frame per step; a FIFO receiver applies
one oldest frame per step. When the FIFO is full, `fifo-drop-oldest` discards
the oldest queued frame, `fifo-drop-newest` discards the incoming frame, and
`fifo-error` fails the step. A sender sends once per step. Fill applies when a
sender has no set-value call or a receiver has no frame: `last-valid` holds,
`null` writes NaN/0/false/empty, `start` uses the declared start value, and
`error` fails the step. A queue receiver or adapter also exposes the addon
output `queue_depth`; it is appended after the runtime parameters, or reuses a
declared output, and is not a wire field or a parameter.

## Generate

```bash
pyfmi-interop generate --model-json model.json --out build/model
pyfmi-interop build build/model --build-dir build/model-build
pyfmi-interop package build/model --library <library> --out demo.fmu
```

The CLI and the Python API emit the same generated model. The composition layer
parses the source, maps the reduction to a `ModelSpec`, and calls the generator;
export selection and the multi-unit vocabulary belong to `pyfmi_sysml`.

Generation emits a small C++17 project: `model_runtime.hpp`,
`model_runtime.cpp`, `model_impl.hpp`, `bindings.cpp`, `model.json`, and
`CMakeLists.txt`, plus the artifacts of the selected serialization backend. The
source contains typed signal members, value-reference accessors,
publish/consume hooks, the `user_step` hook, and the
`pyfmi_interop_create_model` factory.

`--serialization` selects the payload backend (default `protobuf`):

| Backend | `format_id` | Artifacts |
| --- | ---: | --- |
| `protobuf` | 1 | `<Model>.proto`, `wire.json`, `model_wire.cpp`, `wire_conformance.cpp` |
| `packed` | 2 | `wire.json`, `model_wire.cpp`, `wire_conformance.cpp`; deterministic little-endian |
| `opaque` | 0 | known but unsupported for a generated runtime role; only `wire.json` is emitted, with no codec |

Use `protobuf` when peers need a shipped, versionable schema; use `packed` when
both ends build from the same interface and want a tagless positional layout.
`pyfmi-interop serializations` lists registry entries; `opaque` is not a
supported generated-FMU choice. The packed layout, in FMI value-reference
order, is `float64` for real, `int32` for integer, `uint8` (0/1) for boolean,
and a `uint32` byte count followed by UTF-8 bytes for string; there is no tag or
padding. Protobuf fields use the wire fields instead: `1..n` over INPUT/OUTPUT
signals in canonical name order.

The payload message is named from the model interface (the model name when no
interface is set), and each field identifier is the interface name with `.`/`[`
mapped to `_` (`out.value[0]` -> `out_value_0`). Two names that map to the same
identifier are an error, never a silent rename. `wire.json` records the wire
direction per field, which is the inverse of FMI causality: an FMI input is wire
`out`, an FMI output is wire `in`, and parameters are `none`.

FMI value references are zero-based declaration order with parameters included;
wire fields are `1..n` over INPUT/OUTPUT signals only. The two namespaces share
no numbering. The v3 model id hashes the model name plus each wire signal's
name, direction, FMI value reference, and data type. Parameters are excluded;
rates, units, capacities, and start values do not move it.

`model_impl.hpp` holds the empty `user_step` hook and is the one generated file
meant to be edited for model equations. Everything else is build output: change
the IR or a generator template and regenerate rather than hand-editing it.

## Build

```bash
pyfmi-interop build build/actuator_link
```

The build configures the per-model `CMakeLists.txt` in
`build/actuator_link/build/` and links the generated source against the static
runtime and, for a role model, the transport archive.

The transport library is linked whole because the UDP, TCP, Unix, and ZeroMQ
backends register themselves from static initializers, and a plain archive link
would drop them. `pyfmi-interop build` resolves the runtime, transport, and
libzmq locations for the checkout or the installed wheel. The generated project
fails configuration with a clear message when a role model is configured
without the transport include directory or library:

- `PYFMI_INTEROP_TRANSPORT_INCLUDE_DIR` — directory exposing
  `pyfmi_interop/transport/*.hpp`. It is `src/transport/include` in a checkout
  and `_runtime/include` in a wheel.
- `PYFMI_INTEROP_TRANSPORT_LIBRARY` — path to
  `libpyfmi_interop_transport.a` (`.lib` on Windows). The top-level build writes
  it to `build/runtime/`.

## Transport parameters

Transport configuration comes only from build-time metadata and the FMU
parameter interface; the process environment is never read. `transport`,
`local_address`, `peer_address`, and `failure_strategy` are the recognized
parameter keys, for example in an SSV parameter set:

```text
transport        = udp
local_address    = 0.0.0.0:7401
peer_address     = 127.0.0.1:7402
failure_strategy = best-effort
```

- `loopback` — in-process, no endpoint;
- `udp://<local-host>:<port>[?peer=<host>:<port>]` — one datagram per frame;
- `tcp://<local-host>:<port>[?peer=<host>:<port>]` — stream transport;
- `unix:///abs/path.sock` or `unix://@name` (`?peer=` optional) — single-host
  `AF_UNIX` datagram, one datagram per frame;
- `zmq://<local-host>:<port>?role=sender|receiver|adapter&topic=<16 hex>[&peer=<host>:<port>]`
  — ZeroMQ PUB/SUB, one message per frame. `role` and `topic` are channel
  metadata baked in at build time, not parameters; `topic` is the 8-byte v3
  `wire.model_id` as 16 lowercase hex characters, and the SUB filter is that
  8-byte prefix.

`local_address` binds this artifact's endpoint; `peer_address` connects to the
peer's bound endpoint. Ownership is deployment: a one-way role supplies exactly
one of the two, and the adapter supplies both. The same FMU can therefore be
deployed at either end without a rebuild.

```text
# this artifact binds its endpoint; the peer connects to it
transport     = zmq
local_address = 0.0.0.0:5555

# this artifact connects to the peer's bound endpoint
transport     = zmq
peer_address  = 127.0.0.1:5555

# adapter: binds its PUB endpoint and connects its SUB socket
transport     = zmq
local_address = 0.0.0.0:5555
peer_address  = 127.0.0.1:5556
```

A port of `0` asks the OS for an ephemeral port. A missing or empty `transport`
value for a non-`none` role is an error at `fmi2ExitInitializationMode`, never
a loopback default. These parameters are initialization configuration and never
wire fields; the write window is stated once in `docs/breakdown/02-architecture/channel-transport/transport-interface.md`.
Runtime behaviour belongs in `in` ports (`causality="input"`), not parameters.
The full grammar, framing, and validation rules are in `docs/wire.md`.

`failure_strategy` is a separate runtime policy parameter, not a transport
selector: `best-effort` (default) or `strict`. Addon outputs such as
`queue_depth` are FMI outputs, never transport parameters.

`generate` writes `--serialization` into `model.json`; `package` reads it and
bundles only that backend's artifacts. Every FMU also carries
`resources/transport.json`, which documents the parameter contract, the
accepted schemes, the parameter keys, and the model-id topic; there is no
environment fallback.

## Package

```bash
pyfmi-interop package build/actuator_link \
  --library build/actuator_link/build/libActuatorLink.so \
  --out build/actuator_link.fmu
```

Packaging writes `modelDescription.xml` and a deterministic `.fmu` archive. The
archive carries the binary and the wire schema bundle under
`binaries/<platform>/`, and the canonical `model.json`, `runtime.json`, and
`transport.json` under `resources/`. Equal inputs produce byte-identical
archives: entries are sorted, file modes and timestamps are fixed, and the model
GUID is stable.

`package` needs both the generated model directory, for the IR and names, and
the built shared library. The library must exist and match the model name.

## CLI reference

| Command | Purpose |
| --- | --- |
| `pyfmi-interop transports` | List the byte transport names (`loopback`, `udp`, `tcp`, `unix`, `zmq`). |
| `pyfmi-interop serializations` | List payload registry entries; use `protobuf` or `packed` (`opaque` is unsupported for a runtime role). |
| `pyfmi-interop inspect --model-json PATH` | Load and validate IR JSON and print the model summary. |
| `pyfmi-interop schema --model-json PATH --out DIR [--serialization NAME]` | Emit the selected backend's schema bundle (`wire.json`, plus `<Model>.proto` for protobuf). |
| `pyfmi-interop generate --model-json PATH --out DIR [--serialization NAME] [--role ROLE] [--queue STRATEGY] [--queue-capacity N] [--fill STRATEGY]` | Generate C++ from IR JSON. |
| `pyfmi-interop build DIR [--build-dir DIR]` | Configure and build a generated model with CMake. |
| `pyfmi-interop package DIR --library PATH --out FILE.fmu` | Write the FMI 2.0 description and deterministic FMU archive. |

The `generate` command exposes `--serialization`, `--role`, `--queue`,
`--queue-capacity`, and `--fill`, matching the `BuildConfig` fields. Queue and
fill are build-time choices baked into the artifact.

Handled model, input, and build errors print `error: <message>` on stderr and
exit 1; argument errors use the argparse exit code. Run
`pyfmi-interop <command> --help` for the exact options of the installed
version.

## FMI XML notes

- The document is rendered through `pyfmi_interfaces.model_description`;
  `core/interfaces_bridge.py` projects the model onto its reduction.
- The document is FMI 2.0 with exactly one `CoSimulation` element.
- The FMI `modelIdentifier` is the generated model name; the binary in the
  archive uses the same stem.
- Every scalar variable has a unique name. FMI value references are zero-based
  in declaration order, parameters included; they are a separate namespace from
  the wire fields `1..n` over INPUT/OUTPUT signals.
- The four runtime parameters are reused when the interface declares them and
  appended after the interface signals otherwise.
- A queue receiver or adapter also carries `queue_depth`, an INTEGER discrete
  output appended after the runtime parameters or reused when declared; it is
  not a wire field.
- `failure_strategy` is a string parameter (`causality="parameter"`,
  `variability="fixed"`) defaulting to `best-effort` when appended.
- The GUID is the stable uuid5 of the model name in the realtime namespace.
  Rebuilding the same model keeps its identity.
- No generation timestamp is written; archive timestamps are fixed, not read
  from the wall clock.
- The archive places `modelDescription.xml` at the root, the binary and wire
  schema bundle under `binaries/<platform>/`, and the IR and runtime
  descriptions under `resources/`.
- `ModelStructure/Outputs` lists the output variables in index order; optional
  FMI features that the IR does not author are absent rather than emitted as
  placeholders.

## Development

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
ruff check src tests
python -m pytest -m "not slow"
```

`python -m pytest` runs the full suite. CI runs `-m "not slow"` on Python 3.11
and 3.12 after building the runtime; `slow` remains an orthogonal qualifier for
long native runs. SysML ingestion and its end-to-end tests live in
`pyfmi_sysml`.
