---
id: IMP-001
type: imp
title: The FMI layer is still a half-private switch
summary: The CLI can generate only the core facade and cannot package an adapter tree, while adapter manifests still carry fmi_layer
date: 2026-11-20
status: suggested
---

# The FMI layer is still a half-private switch

## Purpose

The maintainer deciding whether the CLI can build both facades uses this open candidate to see the gap between the promised one-facade-per-artifact contract and the current CLI; without it, the adapter stays Python-only by accident.

---

The CLI builds one facade while `INFO-001` promises one per artifact, so the
adapter stays Python-only by accident.

- `generate --model-json` emits only the core facade, because
  `src/pyfmi_interop/cli.py:134-145` passes no layer choice.
- `package` rebuilds only the core facade; an adapter FMU needs a Python caller
  for the `pyfmi_interfaces` document and wire files (`INFO-007`).
- `fmi_layer` remains in the manifest: written at
  `src/pyfmi_interop/core/adapter_render.py:41` and `:93`, valued `psysml2`
  (`src/pyfmi_interop/core/adapter_model.py:52`), and rejected on load
  (`src/pyfmi_interop/core/adapter_render.py:132`).

1. Add a layer option to `generate --model-json` and record enough for
   `package` to rebuild the FMU.
2. Give the adapter its own packaging entry point, reject adapter trees in the
   CLI, and drop `fmi_layer`.

- Done when: one documented command chain per artifact yields a valid FMU with
  the right `modelDescription.xml`, and no manifest carries a field the contract
  does not name.
- Risk: option 1 pulls `pyfmi_interfaces` into the CLI import graph, while
  option 2 keeps the adapter outside the pipe-and-filter CLI; either way the
  archive stays byte-deterministic (`CP-001`).
