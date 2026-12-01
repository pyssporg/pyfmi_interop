# Product Breakdown — pyfmi_interop

Current-state record of the `pyfmi_interop` build path.

Start at [`INDEX.md`](INDEX.md); children run intent, product, architecture, implementation, verification, operation, then evolution (work) and the decision archive (history).

## Common tasks

| Task | Start at |
|---|---|
| Build or package an FMU | [`CP-005`](01-product/use-cases/use-case-generate-a-sender-or-receiver-fmu.md), [`CP-004`](01-product/public-interface.md), [`INFO-008`](05-operation/local-setup.md), [`INFO-009`](05-operation/release.md) |
| Inspect, run, or redeploy an FMU | [`CP-001`](01-product/use-cases/artifact-contract.md), [`CP-003`](01-product/use-cases/byte-transport-contract.md), [`CP-006`](01-product/use-cases/use-case-run-a-generated-fmu-against-a-peer.md) |
| Select data, channel, transport, delivery, or fill | [`CP-008`](01-product/data-interface.md), [`CP-009`](01-product/channel-interface.md), [`CP-010`](01-product/transport-interface.md), [`CP-011`](01-product/delivery-interface.md), [`CP-012`](01-product/fill-strategy.md) |
| Compose generated FMUs in an SSP/SSV | [`CP-007`](01-product/use-cases/use-case-compose-generated-fmus-in-an-ssp-ssv.md), [`CP-010`](01-product/transport-interface.md) |
| Add a signal, wire field, or backend | [`INFO-003`](02-architecture/ir.md), [`CP-008`](01-product/data-interface.md), [`INFO-006`](03-implementation/transport.md), [`INFO-014`](03-implementation/zeromq-backend.md) |
| Change generated C++/CMake or timing | [`INFO-004`](02-architecture/codegen.md), [`INFO-005`](03-implementation/scheduler.md), [`TEST-001`](04-verification/test-strategy.md) |
| Run the test ladder | [`TEST-001`](04-verification/test-strategy.md) |
| Find a past decision | [`ID-*`](decisions/README.md) |

IDs: `CP-` product interface or use case, `INFO-` current-state note, `TEST-` verification, `IMP-` work item, `ID-` archived decision.

## Excludes

Runnable examples live in `examples/`; generated builds in `build/` and `/tmp`; generated sources and FMUs are build output, never checked in; the FMI 2.0 headers are vendored in `3rd_party/fmi2/headers/`.
