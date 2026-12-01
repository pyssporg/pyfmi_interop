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

## Question

Make the FMI-layer choice a real seam again, or keep the adapter Python-only and
delete every leftover switch?

## Evidence

- `pyfmi-interop generate --model-json <model.json> --out <dir>` emits only the
  core facade; `src/pyfmi_interop/cli.py:134-145` passes no layer choice.
- `package` rebuilds only the core facade: an adapter FMU needs a Python caller
  to supply the `pyfmi_interfaces` document and wire files (`INFO-007`).
- The removed switch survives in the manifest: `fmi_layer` is written
  (`src/pyfmi_interop/core/adapter_render.py:41`, `:93`), its value is `psysml2`
  (`src/pyfmi_interop/core/adapter_model.py:52`), and any other value is rejected
  on load (`src/pyfmi_interop/core/adapter_render.py:132`).
- `INFO-001` promises one FMI facade per artifact, but the CLI produces and
  packages one of the two.

## Options

1. Add a layer option to `generate --model-json` and record enough in the
   adapter manifest for `package` to rebuild the FMU.
2. Give the adapter its own packaging entry point, make the CLI reject adapter
   trees with a clear error, and drop `fmi_layer` from the manifests.

## State

- Done when: from a clean checkout, one documented command chain per artifact
  yields a valid FMU with the right `modelDescription.xml`, and no manifest
  carries a field the public contract does not name.
- Risk: option 1 pulls `pyfmi_interfaces` into the CLI import graph; option 2
  keeps the adapter outside the pipe-and-filter CLI. Either way the archive stays
  byte-deterministic (`CP-001`).
- Status: open and suggested; `src/pyfmi_interop/cli.py:54-82` parses no layer
  option.
