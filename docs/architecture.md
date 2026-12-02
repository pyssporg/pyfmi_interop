# Architecture

`pyfmi_interop` is split into a Python generation layer, a reusable C++
runtime, and the generated model that joins them. The generator and the runtime
meet at one interface: `ModelRuntime`. Everything above it is generated; nothing
below it knows the model's signals or equations.

The product contract is organized in four planes: **data** owns the payload and
its wire field numbering, **channel** owns role, direction, mode, and topic,
**transport** owns endpoints and byte movement, and **delivery** owns queue,
fill, and failure policy. Only serialization and transport are chosen at run
time; mode and delivery are baked into each artifact.

## Layers

### Python generation layer

The Python layer is SysML-free and lives in `core/`; SysML ingestion is a
separate composition layer (`pyfmi_sysml`) in another repository.

| Module | Responsibility |
| --- | --- |
| `src/pyfmi_interop/core/spec.py` | `ModelSpec` (the public interface contract) and `BuildConfig` (serialization, role, prefix, mode, queue, queue_capacity, fill). |
| `src/pyfmi_interop/core/ir.py` | `ModelDefinition`, `Signal`, `RateGroup`, the FMI and wire value-reference namespaces, canonical JSON. |
| `src/pyfmi_interop/core/roles.py` | Derives the wire role from FMI causality and validates a narrowing override. |
| `src/pyfmi_interop/core/channel.py` | Channel modes: `single`, `fan-out`, `fan-in`. |
| `src/pyfmi_interop/core/delivery.py` | Queue and fill validation and the generated enum mapping. |
| `src/pyfmi_interop/core/addons.py` | Off-wire addon outputs and their reserved value references. |
| `src/pyfmi_interop/core/runtime_parameters.py` | The synthetic `failure_strategy` parameter. |
| `src/pyfmi_interop/core/timing.py` | Rate and deadline validation, step alignment, schedule construction. |
| `src/pyfmi_interop/core/codegen/` | Emits the C++ source tree and the per-model `CMakeLists.txt`. |
| `src/pyfmi_interop/core/builder.py` | Configures and runs the CMake build. |
| `src/pyfmi_interop/core/packaging.py` | Emits FMI 2.0 `modelDescription.xml` and the deterministic `.fmu` zip. |
| `src/pyfmi_interop/core/pipeline.py` | `Compilation` and `compile_model`: generate, build, package in one call. |
| `src/pyfmi_interop/core/adapter.py` | Public facade for `adapter_from_reduction(reduction, model, ...)`; construction and wire numbering live in `adapter_model.py`, JSON/C++/CMake emission in `adapter_render.py`. |
| `src/pyfmi_interop/cli.py` | The `pyfmi-interop` command surface. |

`core/` imports no SysML package. The old import paths (`pyfmi_interop.ir`,
`.wire`, `.serialization`, `.codegen`, `.builder`, `.packaging`, `.schema`,
`.native`, `.roles`, `.timing`) remain as deprecated re-export-only facades.

SysML is parsed exactly once, outside this repository: `pyfmi_sysml.parse`
loads the architecture, reduces it once, and returns the specification and the
parser-free `Reduction` together; `pyfmi_sysml.generate_adapter` consumes that
`ParsedModel` and calls `core.adapter.adapter_from_reduction` rather than
reloading the file or re-resolving the export unit. Export selection, package
includes, and the `PyfmiInterop` vocabulary belong to that composition layer.

### C++ runtime layer

`src/runtime/` is a static runtime shared by every generated model:

- `ModelRuntime` — the interface between a generated model and the FMI facade,
  the scheduler, and the transports.
- The fixed-step realtime scheduler — owns the clock, the step loop, deadline
  accounting, and the optional spin-wait.
- The wire codec — encodes and decodes the shared envelope and derives the v3
  model id.
- The delivery path — applies the generated queue and fill strategy and records
  the addon values.
- `Transport` — the byte-frame exchange interface and registry.

`src/runtime/` holds the loopback reference backend, and `src/transport/` holds
UDP, TCP, Unix datagram, and ZeroMQ. The registry selects them by name at run
time; protocol bindings are not part of this repository.

### Wire layer

`src/pyfmi_interop/core/wire/` and `src/runtime/src/wire.cpp` implement the
same length-delimited, CRC32-checked, version-tagged envelope, the single
framing authority. Wire version 2 carries `payload_format` in the envelope, so
one framing layer serves every backend. Serialization is a registered seam with
one schema authority per backend: `core/serialization/protobuf.py` emits the
canonical protobuf payload schema, `core/serialization/descriptor.py` emits the
shared `wire.json`, and `packed` is the supported positional backend. `opaque`
is a known backend that emits only `wire.json` and no codec; it is unsupported
for a runtime wire role. `core/schema.py` remains a backwards-compatible facade.
Discovery, medium, and protocol semantics are outside this repository.

### Generated model layer

Per model, codegen emits a small C++17 project (`model_runtime.hpp`,
`model_runtime.cpp`, `model_impl.hpp`, `bindings.cpp`, `model.json`, and
`CMakeLists.txt`) with:

- typed signal members and value-reference accessors;
- publish and consume hooks that carry the step frame;
- the generated `queue_strategy`, `queue_capacity`, and `fill_strategy`;
- the `user_step` hook, where the model's equations belong;
- the global factory `pyfmi_interop_create_model` and its destroy function.

The adapter variant emits the same interface publication and consumes the
corresponding wire direction, but carries no `user_step` and no equations.

Each artifact owns one FMI facade. The core emits the interop facade
(checked-in `src/runtime/src/fmi2_cs_api.cpp` plus
`core/packaging.render_model_description`); the adapter takes its FMI interface,
headers, and model description from `pyfmi_interfaces` and links the runtime
without whole-archive. Both export the same `fmi2*` ABI, so they never share a
binary.

### Wheel layer

The platform wheel (tag `py3-none-<platform>`) carries
`_runtime/libpyfmi_interop_runtime.a`, `_runtime/libpyfmi_interop_transport.a`,
the runtime and transport headers under `_runtime/include/`, and the shared
CMake module `_runtime/cmake/wire.cmake`. The wheel is not pure Python:
both native archives must be built with CMake before `python -m build`.

## Data flow

```text
IR JSON (model.json) ─► ModelDefinition ──────────┐
                                                  ├─► core/codegen/ ─► C++ + CMakeLists.txt
ModelSpec (Python API) ───────────────────────────┘            │
                                                               ▼
                                                core/builder.py ─► CMake ─► model library
                                                               │
                                                               ▼
                                                core/packaging.py ─► modelDescription.xml + .fmu
```

`ModelSpec` projects onto the internal `ModelDefinition`, the only hand-off
between the interface specification, codegen, and packaging. Each downstream
stage reads the same signal order and value references, so the generated
header, the runtime accessors, and the FMI variables cannot disagree.

## Data and channel planes

The data plane is the interface's value set, wire field numbers, and build-time
payload format. Wire signals are INPUT/OUTPUT only, numbered `1..n` in canonical
name order; parameters and addon outputs stay off the wire. Protobuf fields are
those wire fields. The packed payload is different: it concatenates wire
signals in FMI value-reference order, with no tags or padding.

FMI value references are a separate namespace: zero-based in declaration order,
parameters included, owned by the generated FMI interface. Parameters are FMI
variables but never wire fields, so a parameter default change renumbers
neither the wire nor the model id.

The channel plane is direction, role, topology, and topic identity, chosen at
build time:

| FMI causality | Derived role | Wire behavior |
| --- | --- | --- |
| inputs only | `sender` | publishes inputs |
| outputs only | `receiver` | consumes outputs |
| inputs and outputs | `adapter` | publishes inputs and consumes outputs |
| parameters only | `none` | no wire traffic |

`BuildConfig.role` may narrow the derived role, never widen it.
`BuildConfig.mode` selects `single` (one-to-one), `fan-out` (the default,
one-to-many), or `fan-in` (many-to-one, ZeroMQ only). For ZMQ ownership is
selected by the supplied endpoints: local-only binds, peer-only connects, and
both use the canonical publisher-binds for `single`/`fan-out` or
receiver-binds for `fan-in`.

Topic identity comes from the wire model id, not authoring. The v3 id hashes
the model name and each wire signal's name, direction, FMI value reference, and
data type; parameters are excluded. Any wire-interface change, including a
rename or direction change, moves the topic. The 8-byte id is carried in the
frame header and written as 16 lowercase hex characters in the ZMQ topic.

## Delivery and failure

Delivery is build-time behavior: what a sender offers each step, how a receiver
treats incoming frames, and what happens on a gap.

| `BuildConfig.queue` | Queue | Each `fmi2DoStep` | Full queue |
| --- | --- | --- | --- |
| `latest` (default) | none | newest frame replaces outputs | n/a |
| `fifo-drop-oldest` | bounded FIFO | applies one oldest frame | drop oldest |
| `fifo-drop-newest` | bounded FIFO | applies one oldest frame | drop incoming |
| `fifo-error` | bounded FIFO | applies one oldest frame | fail `fmi2DoStep` |

`queue_capacity` bounds the FIFO. A sender has no queue and sends once per
`fmi2DoStep`; with no new set-value calls, fill applies. A receiver with no
frame also applies fill: `last-valid` holds, `null` writes NaN/0/false/empty,
`start` uses the declared start value, and `error` fails the step. A queue
receiver or adapter in the interop facade exposes `queue_depth`, appended after
the runtime parameters or reused when declared; the addon is never a wire field
or a parameter. The pyfmi_interfaces adapter path still lacks the addon
(`IMP-016`) and the queue/fill build path (`IMP-020`).

`failure_strategy` is the one runtime policy parameter (`best-effort` default,
`strict`). It applies to every runtime error class; fatal classes fail under
both values. Endpoint setup and send failure are fatal; peer unavailability,
receive failure, and frame rejection are recoverable; fill and queue policy are
fatal.

## Adapter models and the wire path

The same part definition that yields the realtime model also yields an adapter
model. The adapter carries values on and off the byte transport; it has no
equations and no `user_step`. Its path has four layers:

```text
ModelDefinition IR ─► serializer ─► framing ─► transport
```

- **Serializer — compile-time lifetime.** The backend is chosen when the
  adapter is generated and compiled into it, one payload authority per backend:
  protobuf canonical and `packed` the supported positional backend; `opaque` is
  a known backend with no generated codec and no runtime role. This is the
  dependency boundary.
- **Framing — one authority.** Every backend shares the length-delimited,
  CRC32-checked, version-tagged envelope; wire version 2 adds `payload_format`
  to it. Wire field numbers are append-only and the reserved range stays
  reserved.
- **Transport — run-time lifetime.** Loopback, UDP, TCP, Unix, and ZMQ are
  registered by name and resolved when the adapter runs. This is the deployment
  boundary: endpoints are instance parameters supplied by the SSV parameter
  set, never SSD/SSP content, so an SSP stays portable. Configuration comes
  only from build-time metadata (role, mode, serialization, model-id topic) and
  the FMU parameter interface; the process environment is never read, and a
  missing `transport` for a non-`none` role fails initialization rather than
  falling back to loopback.

The deployment parameter port is initialization-only configuration: its members
are FMI `causality="parameter"`, `variability="fixed"`, and never wire fields.
The recognized keys are `transport`, `local_address`, `peer_address`, and
`failure_strategy`; each is reused when declared and appended otherwise. Runtime
behaviour belongs in `in` ports (FMI
`causality="input"`), not parameters. Addon outputs such as `queue_depth` are
not transport parameters.

One message carries the whole part definition: every input and output signal
field of every port, numbered `1..n` in canonical signal-name order, with
parameters excluded. FMI value references are a separate namespace assigned by
the generated interface — zero-based, declaration order, parameters included —
so `wire.json` carries the wire fields while the FMI model description carries
the value references; a parameter default change renumbers neither the wire nor
the `model_id`. Direction follows FMI causality:

| FMI causality | Adapter role | Wire direction |
| --- | --- | --- |
| `input` | publish | out |
| `output` | consume | in |
| `parameter` | none | never published |

## Realtime design

- **Fixed step.** The scheduler advances by the model's `step_size_s`. Rate
  groups must be integer multiples of that step; `timing.py` validates the plan
  before generation.
- **Preallocated frames.** Signal storage and the `Sample` frames exchanged with
  transports are sized once during initialization. The scheduler reuses the
  same frame every step.
- **No allocation in the step path.** Numeric values are trivially copyable.
  String signals carry a fixed capacity, so the fast path performs no heap
  traffic. A transport backend allocates queues and serialization buffers in
  `initialize()`, never in `send` or `receive`.
- **Deadline and overrun accounting.** Every step has a deadline. The scheduler
  measures completion time, records overruns, and applies the configured policy:
  `Warn` keeps the original schedule, `Skip` re-anchors the next deadline, and
  `Fail` stops the run with an error. An overrun is visible; it is not silently
  absorbed.
- **Optional spin-wait.** A build or runtime option can spin-wait to reduce
  wake-up latency at the cost of CPU. It is not the default.
- **Threads.** The standalone scheduler runs its step loop on the realtime
  thread. The FMI facade is synchronous: `fmi2DoStep` calls
  `ModelRuntime::step` on the caller's thread and creates no background
  thread.

## Transport boundary

The repository defines the wire frame, not a protocol. Byte transports
(`loopback`, `udp`, `tcp`, `unix`, `zmq`) carry the frame; this tree ships the
`Transport` interface and those registered backends, and no protocol binding. A
transport is selected at run time from the URI scheme by `make_transport()`; an
unknown scheme throws `TransportError` listing the registered names rather than
substituting another transport.

The transport seam returns the oldest queued frame and leaves younger frames
queued; the runtime delivery strategy decides whether to apply the newest
(`latest`), apply one oldest (FIFO), or drop according to the queue policy. A
transport backend never silently discards a queued frame. Endpoints are
deployment data resolved only from the instance's parameter interface — never
the process environment, and never SSD/SSP content, so a packaged SSP stays
portable. A missing or empty `transport` value for a non-`none` role is an error
at `fmi2ExitInitializationMode`, never a loopback default.

### Channel plane above transport

The wire envelope is the single authority for the ZMQ topic: the 8-byte model
id comes from the frame header, not a module-side copy. Modules decide what a
message is and what guarantee is required; ZMQ decides how bytes move. Frame
bytes are never interpreted in socket code, and no module may claim a delivery
property libzmq does not provide. Best-effort fan-out is the accepted default; a
lossless consumer needs a different transport contract, not a stronger claim
about PUB.

`role`, `mode`, and `topic` are channel metadata baked into the artifact by
`BuildConfig`; they never enter the payload or `wire.json`. `single` and
`fan-out` have the sender PUB-bind and the receiver SUB-connect; `fan-in` has
the sender PUB-connect and the receiver XSUB-bind, resending the subscription
on connect because a bound `SUB` receives nothing. The runtime interface is the
generated FMU and its parameters, not a language client, and the transport
backend only moves bytes. All modes stay best-effort.

## Generated versus runtime boundary

| Owned by the generator | Owned by the runtime | Owned by the user |
| --- | --- | --- |
| signal members and accessors | `ModelRuntime`, scheduler, `Transport` registry | `user_step` equations |
| publish/consume hooks | loopback frames and transport lifecycle | transport configuration values |
| queue, fill, and mode metadata | delivery policy, FMI facade, and deadline accounting | model parameters and initial values |
| factory and CMakeLists | static runtime and headers | — |
| FMI XML and archive | addon outputs | — |

Generated sources are build output, with one exception: `model_impl.hpp` holds
the `user_step` hook and is the only generated file meant to be edited. Change
the IR, a generator module, or a template for everything else, then regenerate;
a hand edit to any other generated file is lost on the next build and hides the
real source of the change.
