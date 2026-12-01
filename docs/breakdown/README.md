# Product Breakdown — pyfmi_interop

Current-state record of the `pyfmi_interop` build path.

Start at [`INDEX.md`](INDEX.md); children run intent, product, architecture, implementation, verification, operation, then evolution (work) and the decision archive (history).

## Common tasks

| Task | Start at |
|---|---|
| Build or package an FMU | [`CP-001`](01-product/artifact-contract.md), [`INFO-008`](05-operation/local-setup.md), [`INFO-009`](05-operation/release.md) |
| Add or change a transport | [`CP-003`](01-product/byte-transport-contract.md), [`INFO-006`](03-implementation/transport.md) |
| Add a signal or wire field | [`INFO-003`](02-architecture/ir.md), [`CP-001`](01-product/artifact-contract.md) |
| Change generated C++ or CMake | [`INFO-004`](02-architecture/codegen.md) |
| Run the test ladder | [`TEST-001`](04-verification/test-strategy.md) |
| Find a past decision | [`ID-*`](decisions/README.md) |

IDs: `CP-` product contract, `INFO-` current-state note, `TEST-` verification, `IMP-` work item, `ID-` archived decision.

## Excludes

Runnable examples live in `examples/`; generated builds in `build/` and `/tmp`; generated sources and FMUs are build output, never checked in; the FMI 2.0 headers are vendored in `3rd_party/fmi2/headers/`.
