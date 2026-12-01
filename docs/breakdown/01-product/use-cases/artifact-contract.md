---
id: CP-001
type: capability
title: Use case: inspect a packaged FMU
summary: An integrator opens a generated FMU to confirm its variables and deployment settings without the build tree.
date: 2026-11-19
status: current
---

# Use case: inspect a packaged FMU

## Purpose

The integrator receiving a generated package uses this scenario to decide whether the archive matches the interface; without it, a package is trusted on its filename alone.

---

An integrator asks: “What is in this FMU, and can I trust it?”

The actor gets a valid FMI 2.0 CoSimulation FMU whose interface variables match the interface with no duplicates, whose parameters are not payload (`CP-008`), whose addon outputs are extra and off-wire (`CP-013`), and whose bytes reproduce identically from equal inputs (`CP-004`).

Success is observable: the same archive opens on another supported host, its contents name the interface it was built from, and equal inputs reproduce it byte for byte. The FMU is the deployment unit and carries no build tree.

Archive layout and entry order are packaging mechanics, not the product promise; the promise is a valid, deterministic, self-describing FMU (`CP-004`).
