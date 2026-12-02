---
title: Suggested improvements
summary: Candidate improvements awaiting selection.
---

# Suggested improvements

## Contents

<!-- pb:index:start -->
<!-- GENERATED FILE — do not edit. Regenerate with `pb registers`. -->
- **IMP-011** [Adapter artifacts have no CLI or compile entry point](adapter-artifacts-have-no-cli-or-compile-entry-point.md) — CP-004 names the CLI and compile_model as the build surface, but both emit only the interop facade.
- **IMP-016** [Adapter interface lacks failure_strategy and queue_depth](adapter-interface-lacks-failure-strategy-and-queue-depth.md) — The adapter reduction does not append missing runtime parameters or the queue_depth addon output.
- **IMP-020** [Adapter build API lacks queue and fill](adapter-build-api-lacks-queue-and-fill.md) — The adapter build accepts serialization, role, prefix, and mode, but not the delivery queue, capacity, or fill policy.
- **IMP-022** [Remove channel mode from the build contract](remove-channel-mode-from-the-build-contract.md) — Remove single/fan-out/fan-in from BuildConfig and make role the only channel choice, with topology handled by the transport.
<!-- pb:index:end -->
