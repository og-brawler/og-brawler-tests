<!-- SPDX-License-Identifier: BUSL-1.1 -->
# BrawlerJoltRadialGoldenTraceTest — rationale

Source: `BrawlerJoltRadialGoldenTraceTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag. The scene is in
`GoldenTraceRadialScenario-rationale.md`; the event log in `GoldenTraceReferenceScene-rationale.md`; the harness in
`GoldenTraceScene-rationale.md`; the format, metrics and envelope in `GoldenTraceFormat-rationale.md`.

## 1. The cases

The file follows `BrawlerJoltGoldenTraceTest.cpp`: the recorded views over `BrawlerJoltRadialGolden.inl` and
`BrawlerJoltRadialGoldenEnvelope.inl` (both included inside the namespace `radialGoldenData`, as the slope golden
does, so the four scenes' `goldenTraceData` never meet), and four cases.

| case | tag | what it does |
|---|---|---|
| `BrawlerJoltRadialGoldenTrace.ScriptCoversEveryTickOnce` | `[GoldenTrace]` | every character has exactly one script row on every tick (`ticksNotCoveredOnce` is 0) |
| `BrawlerJoltRadialGoldenTrace.MatchesTheRecordedTrace` | `[GoldenTrace]` | runs the scene and compares it with the recording (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltRadialGoldenTrace.SceneHoldsItsEvents` | `[GoldenTrace]` | runs the event log (`observe`), prints it, and checks that a swing start of sequences 0, 1 and 4, a follow-up chain, a dual press (restart or queue), a melee hit and a melee guard block, at least one each; and the forbidden inputs never occur: actionIdTicks and heldProjectilePressTicks are 0, as are the Hadouken launches and the projectile spawns |
| `BrawlerJoltRadialGoldenTrace.Record` | `[.GoldenRecord]` | hidden; writes the two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |

The self-check runs the scene a second time rather than reading the recording, so it fails on today's code, not on
the recorded file.

## 2. The recording

Recorded by og-brawler-feature-separation task A0c with today's recorder: 400 ticks, 321 samples, 120
fields. Two recordings in a row were byte-identical, and the recorder itself requires a repeated run to match the
first bit for bit before it writes.
