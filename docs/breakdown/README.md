# Product Breakdown — pyfmi_interop

Current-state record of `pyfmi_interop`: an interface specification (IR JSON or a `ModelSpec`) becomes an optimized C++17 realtime model, an adapter model on one versioned wire, and a packaged FMI 2.0 CoSimulation FMU.

Start here: [`INDEX.md`](INDEX.md). Read in order: [`00-intent/`](00-intent/INDEX.md) intent, [`01-product/`](01-product/INDEX.md) product, [`02-architecture/`](02-architecture/INDEX.md) architecture, [`03-implementation/`](03-implementation/INDEX.md) implementation, [`04-verification/`](04-verification/INDEX.md) verification, [`05-operation/`](05-operation/INDEX.md) operation.

## Common tasks

| Task | Start at |
|---|---|
| Build or package an FMU | [`05-operation/`](05-operation/INDEX.md) and [`01-product/artifact-contract.md`](01-product/artifact-contract.md) (`CP-001`) |
| Add or change a transport | [`01-product/byte-transport-contract.md`](01-product/byte-transport-contract.md) (`CP-003`) and [`03-implementation/transport.md`](03-implementation/transport.md) (`INFO-006`) |
| Add a signal or wire field | [`02-architecture/ir.md`](02-architecture/ir.md) (`INFO-003`) and [`01-product/artifact-contract.md`](01-product/artifact-contract.md) (`CP-001`) |
| Change generated C++ or CMake | [`02-architecture/codegen.md`](02-architecture/codegen.md) (`INFO-004`) |
| Run the test ladder | [`04-verification/test-strategy.md`](04-verification/test-strategy.md) (`TEST-001`) |
| Find a past decision | [`decisions/README.md`](decisions/README.md) (`pb archive list`, `docs/archive/README.md`) |

## Layers and work

The six claim layers are intent, product, architecture, implementation, verification, and operation. `review` is a declared scrutiny layer with no leaf yet; `06-evolution` is the work layer, whose funnel runs suggested, then selected, then implemented; the decision archive is dated history only.

## Node IDs

| Prefix | Kind |
|---|---|
| `INFO-` | informational leaf: current state or rationale |
| `CP-` | product contract a consumer relies on |
| `TEST-` | verification strategy or matrix |
| `IMP-` | improvement candidate in the evolution funnel |
| `ID-` | dated decision record in the archive |

## Boundary Rule

A document's home is the layer whose question it answers; information flows downward only. Current state lives in layer leaves, history in the decision archive, and tracking in the generated registers. This README is a front door; each folder's `INDEX.md` lists its children, and body prose cites an owning node by ID.

## Excludes

Runnable examples live in `examples/`; generated builds in `build/` and `/tmp`; generated sources and FMUs are build output and never checked in; the FMI 2.0 headers are vendored in `3rd_party/fmi2/headers/`.
