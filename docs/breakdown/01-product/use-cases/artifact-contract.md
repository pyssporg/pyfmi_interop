---
id: CP-001
type: capability
title: Use case: inspect a packaged FMU
summary: An integrator opens a generated FMU to confirm its variables, wire, and deployment resources without the build tree.
date: 2026-11-19
status: current
---

# Use case: inspect a packaged FMU

## Purpose

The integrator receiving a generated package uses this scenario to decide whether the archive matches the interface; without it, a package is trusted on its filename alone.

---

An integrator asks: “What is in this FMU, and can I trust it?”

The actor gets a valid FMI 2.0 CoSimulation FMU: the declared variables once, deterministic bytes, and self-describing resources for variables, wire, and deployment. Parameters stay off the wire, and FMI value references remain separate from wire field numbers (`INFO-003`, `CP-008`).

Success is observable: the same archive opens on another machine, its resources name the interface, and equal inputs reproduce it byte for byte. The FMU is the deployment unit and carries no build tree.

Archive layout and document ordering are packaging mechanics (`INFO-015`); the product promises validity, determinism, and self-description, not a particular entry order.
