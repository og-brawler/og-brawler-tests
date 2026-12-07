<!-- SPDX-License-Identifier: BUSL-1.1 -->
# BrawlerJoltInteractionGoldenTraceTest — rationale

Source: `BrawlerJoltInteractionGoldenTraceTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag. The scene is in
`GoldenTraceInteractionScenario-rationale.md`; the event log in `GoldenTraceReferenceScene-rationale.md`; the harness in
`GoldenTraceScene-rationale.md`; the format, metrics and envelope in `GoldenTraceFormat-rationale.md`.

## 1. The cases

The file follows `BrawlerJoltGoldenTraceTest.cpp`: the recorded views over `BrawlerJoltInteractionGolden.inl` and
`BrawlerJoltInteractionGoldenEnvelope.inl` (both included inside the namespace `interactionGoldenData`, as the slope golden
does, so the four scenes' `goldenTraceData` never meet), and four cases.

| case | tag | what it does |
|---|---|---|
| `BrawlerJoltInteractionGoldenTrace.ScriptCoversEveryTickOnce` | `[GoldenTrace]` | every character has exactly one script row on every tick (`ticksNotCoveredOnce` is 0) |
| `BrawlerJoltInteractionGoldenTrace.MatchesTheRecordedTrace` | `[GoldenTrace]` | runs the scene and compares it with the recording (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltInteractionGoldenTrace.SceneHoldsItsEvents` | `[GoldenTrace]` | runs the event log (`observe`), prints it, and checks that a Hadouken right after a swing, a held-projectile press deferring a follow-up, a same-tick swing and projectile hit on one target, a melee guard block, a projectile guard block, a projectile hit on a flinching target and one taking the on-flinch row, at least one each |
| `BrawlerJoltInteractionGoldenTrace.Record` | `[.GoldenRecord]` | hidden; writes the two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |

The self-check runs the scene a second time rather than reading the recording, so it fails on today's code, not on
the recorded file.

## 2. The recording

Recorded by og-brawler-feature-separation task A0c with today's recorder: 330 ticks, 307 samples, 120
fields. Two recordings in a row were byte-identical, and the recorder itself requires a repeated run to match the
first bit for bit before it writes.
