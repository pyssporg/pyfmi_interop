---
id: INFO-011
type: info
title: Attribute semantics
summary: The composition layer extracts plain attribute values and interop owns every timing, type, identity and capacity decision.
date: 2026-11-22
status: current
---

# Attribute semantics

## Purpose

The composition mapper and generator maintainer deciding how an authored attribute becomes an interface value need one rule home; without it, timing or capacity is parsed twice.

---

`core/attributes.py` is the one home for the rules that turn authored attribute values into interface decisions; it receives plain strings and numbers and never a parser object or a dialect name. The composition layer extracts and merges plain values and hands them over, and it does not re-derive spelling, precedence, types, or identity.

Timing keys are read in this order: `step_size_s`/`step_size` -> `period_s`/`period` -> `rate_hz`/`rate`; `period` is seconds at or below 1 and hertz above 1. Step precedence is: explicit override -> system scope -> component -> port -> 1 kHz default, and an explicit signal rate key outranks the period and step spellings, so a port overrides its component.

The module also owns the FMI type and causality maps, the 256-byte string capacity, the C-identifier sanitiser, the model-name fallback, and `signal_from_values`; `adapter_model.py` imports the same type map and capacity. A non-numeric, non-positive, or unsupported value raises `ValueError` here, before generation.
