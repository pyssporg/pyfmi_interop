---
title: Implemented
summary: Finished improvements, kept as the record of what was done.
---

# Implemented

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **IMP-003** [Extract the SysML vocabulary into pyssp_sysml_definitions](extract-pyssp-sysml-definitions.md) — PysspCore and artifact vocabularies install as a dependency-free artifact while the parser keeps the IR and policies
- **IMP-004** [Rename pyfmi_sysml2 to pyfmi_interfaces with a shim](rename-pyfmi-sysml2-to-pyfmi-interfaces.md) — The shared FMI interface model and emitters ship as pyfmi_interfaces, and pyfmi_sysml2 re-exports them for one deprecation window
- **IMP-005** [Extract pyfmi_sysml from the interop sysml boundary](extract-pyfmi-sysml-from-interop.md) — A separate pyfmi_sysml composition layer loads through pycps_sysml, reduces once, maps to ModelSpec, and calls the interop generator
- **IMP-006** [Make pyfmi_interfaces parser-free and drop interop's SysML surface](make-pyfmi-interfaces-parser-free.md) — The interface package emits from the FMI interface model, and interop loses its sysml extra, its --sysml flag, and the upstream dependency
- **IMP-007** [Make the FMU the only runtime interface](make-the-fmu-the-only-runtime-interface.md) — The Python runtime client, the codec-side role, and the Python-only fan-in are gone; generated artifacts exchange frames in both channel modes.
- **IMP-012** [Add single channel mode](single-channel-mode.md) — single joins fan-out and fan-in as a build-time mode that a generated artifact carries into the codec and transport URI.
- **IMP-013** [Add delivery and fill strategies](delivery-and-fill-strategies.md) — BuildConfig selects four queue strategies and four fill strategies, and the generated artifact applies them per step.
- **IMP-014** [Add the failure_strategy parameter](failure-strategy-parameter.md) — One fixed parameter selects best-effort or strict recovery per runtime error class, and fatal classes fail under both.
- **IMP-015** [Separate FMI and wire namespaces and move the topic to v3](fmi-wire-namespaces-and-v3-topic.md) — FMI value references stay zero-based declaration order while wire fields are 1..n over signals, and the model id hashes name, direction, reference, and type.
- **IMP-017** [ZMQ owner is orthogonal to channel mode](zmq-owner-is-orthogonal-to-mode.md) — The runtime infers the bind side from the supplied endpoints and carries an explicit owner, so either publisher or subscriber can own in every mode.
- **IMP-018** [Static intent boundary checks](static-intent-boundary-checks.md) — The static marker now carries a source-and-generated-tree check for equations, ingestion, runtime environment, and endpoint drift.
- **IMP-019** [Cross-process determinism](cross-process-determinism.md) — Two independent interpreters generate and package equal input and produce byte-identical FMUs.
- **IMP-021** [Append missing runtime parameters and addon outputs](append-missing-runtime-variables.md) — Runtime parameters and addon outputs are reused when the interface declares them and appended with the next free FMI value reference otherwise.
<!-- pb:index:end -->
