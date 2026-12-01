---
title: Product
summary: The artifact, realtime execution, and byte transport contracts a generated model promises.
---

# Product

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **CP-001** [Artifact contract](artifact-contract.md) — A packaged model is a deterministic FMI 2.0 CoSimulation FMU carrying one generated realtime binary and the IR's variable set.
- **CP-002** [Realtime execution contract](realtime-contract.md) — The generated runtime advances by a fixed step with preallocated frames, no allocation in the step path, and visible deadline accounting.
- **CP-003** [Byte transport contract](byte-transport-contract.md) — The repository defines the wire frame and one Transport interface; the loopback backend is always built, and no protocol binding ships.
- **CP-004** [The runtime interface is the FMU](the-runtime-interface-is-the-fmu.md) — The generated FMU and its parameter interface are the only runtime surface; Python is the build path.
<!-- pb:index:end -->
