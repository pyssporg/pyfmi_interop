---
title: Product
summary: The public build/runtime interface, the data/channel/transport selection, and the use cases a generated model serves.
---

# Product

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **CP-001** [Use case: inspect a packaged FMU](artifact-contract.md) — An integrator opens a generated FMU to confirm its variables, wire, and deployment resources without the build tree.
- **CP-003** [Use case: deploy the same FMU at a different endpoint](byte-transport-contract.md) — An integrator points a generated FMU at another peer by changing deployment values, without rebuilding the artifact.
- **CP-004** [Public interface](public-interface.md) — A caller supplies IR JSON or a ModelSpec plus BuildConfig and receives a valid deterministic FMI 2.0 CoSimulation FMU; its fixed parameters are the only runtime surface.
- **CP-005** [Use case: generate a sender or receiver FMU](use-case-generate-a-sender-or-receiver-fmu.md) — An integrator turns one interface specification into an FMU that publishes its inputs or consumes its outputs.
- **CP-006** [Use case: run a generated FMU against a peer](use-case-run-a-generated-fmu-against-a-peer.md) — An integrator deploys a generated FMU, supplies transport and endpoints through its parameters, and exchanges the declared values with a peer.
- **CP-007** [Use case: compose generated FMUs in an SSP/SSV](use-case-compose-generated-fmus-in-an-ssp-ssv.md) — A system integrator composes generated sender and receiver FMUs without baking endpoints into the SSP, and supplies runtime values from the SSV.
- **CP-008** [Data interface](data-interface.md) — The build selects one payload format over the interface's INPUT/OUTPUT signals; parameters stay off the wire.
- **CP-009** [Channel interface](channel-interface.md) — Causality derives the role, the build selects fan-out or fan-in, and the wire model id derives the topic.
- **CP-010** [Transport interface](transport-interface.md) — The runtime transport parameter and endpoint parameters select byte movement; missing or unknown values fail initialization.
<!-- pb:index:end -->
