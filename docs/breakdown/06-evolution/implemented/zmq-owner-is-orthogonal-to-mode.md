---
id: IMP-017
type: imp
title: ZMQ owner is orthogonal to channel mode
summary: The runtime infers the bind side from the supplied endpoints and carries an explicit owner, so either publisher or subscriber can own in every mode.
date: 2026-12-01
status: implemented
---

# ZMQ owner is orthogonal to channel mode

## Purpose

The integrator choosing which side owns a ZeroMQ endpoint uses this record to see how ownership is selected independently of mode; without it, single and fan modes force the same bind side.

---

**Question:** can either publisher or subscriber own the endpoint regardless of the channel mode?

Yes. A one-way role that supplies only `local_address` becomes `owner=local`; one that supplies only `peer_address` becomes `owner=peer`; both addresses use the canonical arrangement. The resolver emits `owner` into the ZMQ URI (`src/runtime/src/fmi2_cs_api.cpp:198`), and the backend binds or connects the publisher and subscriber accordingly (`src/transport/src/zmq_transport.cpp:194`). Fan-in reversed uses an XPUB bind on the sender and an XSUB connect on the receiver; the canonical paths are unchanged.

- Acceptance: both ownership arrangements round-trip in `single`, `fan-out`, and `fan-in`; an adapter still uses both ends.
- Evidence: `src/runtime/tests/test_transport.cpp:209`, `:557`, `:672`; `tests/e2e/test_channel_matrix.py:265`; `ctest --test-dir build`.
- Done when: changing the owner does not change the mode and no mode implies a bind side (`TEST-004`).
