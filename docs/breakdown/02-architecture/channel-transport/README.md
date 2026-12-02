# Channel and transport

This folder owns the channel plane (role, direction, topic identity) and the transport seam (registered backends, endpoint ownership, byte movement). It states the contracts a generated FMU obeys; payload and framing stay in [`../data-wire/INDEX.md`](../data-wire/INDEX.md), and delivery and failure policy in [`../delivery-failure-addons.md`](../delivery-failure-addons.md) and [`../failure-handling.md`](../failure-handling.md).

The contents are the register in [`INDEX.md`](INDEX.md). Read next: [`../../03-implementation/INDEX.md`](../../03-implementation/INDEX.md) for the configuration surface that sets these contracts.
