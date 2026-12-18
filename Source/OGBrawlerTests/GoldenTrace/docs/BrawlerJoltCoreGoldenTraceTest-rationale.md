<!-- SPDX-License-Identifier: BUSL-1.1 -->
# BrawlerJoltCoreGoldenTraceTest — rationale

Source: `BrawlerJoltCoreGoldenTraceTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag. The scene is in
`GoldenTraceCoreScenario-rationale.md`; the event log in `GoldenTraceReferenceScene-rationale.md`; the
harness in `GoldenTraceScene-rationale.md`; the format, metrics and envelope in `GoldenTraceFormat-rationale.md`.

## 1. The cases

The file follows `BrawlerJoltGoldenTraceTest.cpp`: one stored trace, a golden and its envelope, per field owner the
scene stores (`GoldenTraceScene-rationale.md` §6): `BrawlerJoltCoreGoldenCore.inl` with `BrawlerJoltCoreGoldenCoreEnvelope.inl`, in this folder. Each pair is included inside a
namespace of its own (`coreGoldenCoreData`), as the slope golden does, so no two traces' `goldenTraceData` meet.

| case | tag | what it does |
|---|---|---|
| `BrawlerJoltCoreGoldenTrace.ScriptCoversEveryTickOnce` | `[GoldenTrace]` | every character has exactly one script row on every tick (`ticksNotCoveredOnce` is 0) |
| `BrawlerJoltCoreGoldenTrace.MatchesTheRecordedCoreTrace` | `[GoldenTrace]` | runs the scene with the core's owner and compares it with that owner's stored trace (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltCoreGoldenTrace.SceneHoldsItsEvents` | `[GoldenTrace]` | runs the event log (`observe`), prints it, and checks that floorWalkTicks, rampTicks, plateauTicks and frozenTicks are above 0 (the scene has no attack, so its frozen ticks are a held guard's), deaths and respawns at least 1; and the forbidden inputs never occur: attackButtonTicks, actionIdTicks and heldProjectilePressTicks are 0, as are the swing starts and the Hadouken launches |
| `BrawlerJoltCoreGoldenTrace.RecordCore` | `[.GoldenRecord]` | hidden; writes the core's two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |

The scene also stores the radial's trace: the radial's fields move in this scene although it has no attack (the weapon
body follows the capsule every tick). Its test is `Attacks/Radial/RadialCoreSceneGoldenTraceTest.cpp`
(`RadialCoreSceneGoldenTraceTest-rationale.md`). The projectile's fields hold one value through the scene, so it stores
no projectile trace; task A25b's union check proved the values constant from the stored data, until
og-brawler-feature-separation task G2d deleted it.

The event check runs the scene a second time rather than reading a recording, so it fails on today's code, not on
a recorded file.

## 2. The recording

og-brawler-feature-separation task A25b (2026-12-10) recorded the core's trace: 329 samples, 38 fields. Task A0c's
unsplit trace of the scene (440 ticks, 329 samples, 120 fields) stayed here as `BrawlerJoltCoreGolden.inl` for
A25b's union check, which compared the stored traces with it; og-brawler-feature-separation task G2d deleted both, and
re-ran the record case: only the golden's generator line changed, to `BrawlerJoltCoreGoldenTrace.RecordCore`. The
recorder requires a repeated run to match the first bit for bit before it writes.
