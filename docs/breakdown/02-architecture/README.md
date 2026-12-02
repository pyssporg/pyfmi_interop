# Architecture

Read it to decide how the parts fit and where a structural change belongs.

Start with the system decomposition, then the topic folders; [`INDEX.md`](INDEX.md) lists the leaves.

The [`channel-transport`](channel-transport/INDEX.md) folder owns role, direction, topic, the transport registry, and endpoint ownership; the [`data-wire`](data-wire/INDEX.md) folder owns wire field numbering, data types, payload backends, the envelope, and the two number spaces. Product promises stay in [`01-product`](../01-product/INDEX.md); concrete files and settings in [`03-implementation`](../03-implementation/INDEX.md); evidence in [`04-verification`](../04-verification/INDEX.md).

Folder contents: [`INDEX.md`](INDEX.md).

Read next: [`../03-implementation/INDEX.md`](../03-implementation/INDEX.md).
