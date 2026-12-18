<!-- SPDX-License-Identifier: BUSL-1.1 -->
# BrawlerJoltInteractionGoldenTraceTest — rationale

Source: `BrawlerJoltInteractionGoldenTraceTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag. The scene is in
`GoldenTraceInteractionScenario-rationale.md`; the event log in `GoldenTraceReferenceScene-rationale.md`; the
harness in `GoldenTraceScene-rationale.md`; the format, metrics and envelope in `GoldenTraceFormat-rationale.md`.

## 1. The cases

The file follows `BrawlerJoltGoldenTraceTest.cpp`: one stored trace, a golden and its envelope, per field owner the
scene stores (`GoldenTraceScene-rationale.md` §6): `BrawlerJoltInteractionGoldenCore.inl` with `BrawlerJoltInteractionGoldenCoreEnvelope.inl`; `BrawlerJoltInteractionGoldenRadial.inl` with `BrawlerJoltInteractionGoldenRadialEnvelope.inl`; `BrawlerJoltInteractionGoldenProjectile.inl` with `BrawlerJoltInteractionGoldenProjectileEnvelope.inl`, in this folder. Each pair is included inside a
namespace of its own (`interactionGoldenCoreData`, `interactionGoldenRadialData`, `interactionGoldenProjectileData`), as the slope golden does, so no two traces' `goldenTraceData` meet.
Each record case passes the writer the docs pointer line `// ../../GoldenTrace/docs/GoldenTraceFormat-rationale.md`, the path to the format's docs from this folder, so every stored file here carries a pointer that resolves (`GoldenTraceFormat-rationale.md` §3).

| case | tag | what it does |
|---|---|---|
| `BrawlerJoltInteractionGoldenTrace.ScriptCoversEveryTickOnce` | `[GoldenTrace]` | every character has exactly one script row on every tick (`ticksNotCoveredOnce` is 0) |
| `BrawlerJoltInteractionGoldenTrace.MatchesTheRecordedCoreTrace` | `[GoldenTrace]` | runs the scene with the core's owner and compares it with that owner's stored trace (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltInteractionGoldenTrace.MatchesTheRecordedRadialTrace` | `[GoldenTrace]` | runs the scene with the radial's owner and compares it with that owner's stored trace (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltInteractionGoldenTrace.MatchesTheRecordedProjectileTrace` | `[GoldenTrace]` | runs the scene with the projectile's owner and compares it with that owner's stored trace (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltInteractionGoldenTrace.SceneHoldsItsEvents` | `[GoldenTrace]` | runs the event log (`observe`), prints it, and checks that a Hadouken right after a swing, a held-projectile press deferring a follow-up, a same-tick swing and projectile hit on one target, a melee guard block, a projectile guard block, a projectile hit on a flinching target and one taking the on-flinch row, at least one each |
| `BrawlerJoltInteractionGoldenTrace.RecordCore` | `[.GoldenRecord]` | hidden; writes the core's two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |
| `BrawlerJoltInteractionGoldenTrace.RecordRadial` | `[.GoldenRecord]` | hidden; writes the radial's two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |
| `BrawlerJoltInteractionGoldenTrace.RecordProjectile` | `[.GoldenRecord]` | hidden; writes the projectile's two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |

The event check runs the scene a second time rather than reading a recording, so it fails on today's code, not on
a recorded file.

## 2. The recording

og-brawler-feature-separation task A25b (2026-12-10) recorded the three traces, 307 samples each: the core's 38
fields, the radial's 32, the projectile's 50. Task A0c's unsplit trace of the scene (330 ticks, 307 samples, 120
fields) stayed in `GoldenTrace/` as `BrawlerJoltInteractionGolden.inl` for A25b's union check, which compared the
stored traces with it; og-brawler-feature-separation task G2d deleted both, and re-ran the three record cases: only each
golden's generator line changed, to its record case's name. The recorder requires a repeated run to match the first bit
for bit before it writes.
