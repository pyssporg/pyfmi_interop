# Product Breakdown — pyfmi_interop

Current-state record of the `pyfmi_interop` build path.

Start at [`INDEX.md`](INDEX.md); the children run intent, product, implementation, verification, then evolution (work) and the decision archive (history).

## Common tasks

| Task | Start at |
|---|---|
| Build or package an FMU | [`CP-005`](01-product/use-cases/use-case-generate-a-sender-or-receiver-fmu.md), [`CP-004`](01-product/public-interface.md) |
| Inspect, run, or redeploy an FMU | [`CP-001`](01-product/use-cases/artifact-contract.md), [`CP-003`](01-product/use-cases/byte-transport-contract.md), [`CP-006`](01-product/use-cases/use-case-run-a-generated-fmu-against-a-peer.md) |
| Select data, channel, transport, delivery, or fill | [`CP-008`](01-product/data-interface.md), [`CP-009`](01-product/channel-interface.md), [`CP-010`](01-product/transport-interface.md), [`CP-011`](01-product/delivery-interface.md), [`CP-012`](01-product/fill-strategy.md) |
| Find a build or runtime setting | [`INFO-004`](03-implementation/configuration-surface.md) |
| Compose generated FMUs in an SSP/SSV | [`CP-007`](01-product/use-cases/use-case-compose-generated-fmus-in-an-ssp-ssv.md), [`CP-010`](01-product/transport-interface.md) |
| Verify a contract or the test ladder | [`TEST-001`](04-verification/test-strategy.md), [`TEST-002`](04-verification/interop-matrix-for-generated-artifacts.md), [`TEST-009`](04-verification/intent-boundary-checks.md) |
| Find a past decision | [`ID-*`](decisions/README.md) |

IDs: `CP-` product interface or use case, `INFO-` current-state note, `TEST-` verification, `IMP-` work item, `ID-` archived decision.

## Excludes

Runnable examples live in `examples/`; generated builds in `build/` and `/tmp`; generated sources and FMUs are build output, never checked in; the FMI 2.0 headers are vendored in `3rd_party/fmi2/headers/`.
