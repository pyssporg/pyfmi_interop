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

An implementing application loads a sender or receiver FMU and speaks the wire; nothing else crosses.

A caller hands in IR JSON or `ModelSpec` plus `BuildConfig` and receives a packaged FMU whose parameter interface configures the wire.

Python is the build path.

The failure condition is a second runtime interface: any other documented way to speak the wire reopens the parity problem this boundary closes.
