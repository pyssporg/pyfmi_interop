---
id: CP-004
type: capability
title: The runtime interface is the FMU
summary: The generated FMU and its parameter interface are the only runtime surface; Python is the build path.
date: 2026-12-01
status: current
---

# The runtime interface is the FMU

## Purpose

The composition and implementor deciding what to depend on needs one boundary — the FMU and its parameters — so they do not bind to a Python, C, or C++ client kept in parity; without it, every language becomes a second product.

---

The artifact is the contract. A caller hands in an interface specification — IR JSON or `ModelSpec` — plus `BuildConfig`, and receives a packaged FMU whose parameter interface (`transport`, `bind_address`, `peer_address`) configures the wire. Nothing else crosses the boundary: an implementing application loads a sender FMU or a receiver FMU and never imports this package at run time.

Python is the build path: it owns generation, adapter emission, packaging, and the CLI, and `pyfmi_sysml` composes SysML through that build API.

The failure condition is a second runtime interface: any documented way to speak the wire that is not a generated FMU reopens the parity problem this boundary closes.
