<!-- SPDX-License-Identifier: BUSL-1.1 -->
# BrawlerJoltProjectileGoldenTraceTest — rationale

Source: `BrawlerJoltProjectileGoldenTraceTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag. The scene is in
`GoldenTraceProjectileScenario-rationale.md`; the event log in `GoldenTraceReferenceScene-rationale.md`; the
harness in `GoldenTraceScene-rationale.md`; the format, metrics and envelope in `GoldenTraceFormat-rationale.md`.

## 1. The cases

The file follows `BrawlerJoltGoldenTraceTest.cpp`: one stored trace, a golden and its envelope, per field owner the
scene stores (`GoldenTraceScene-rationale.md` §6): `BrawlerJoltProjectileGoldenCore.inl` with `BrawlerJoltProjectileGoldenCoreEnvelope.inl`; `BrawlerJoltProjectileGoldenProjectile.inl` with `BrawlerJoltProjectileGoldenProjectileEnvelope.inl`, in this folder. Each pair is included inside a
namespace of its own (`projectileGoldenCoreData`, `projectileGoldenProjectileData`), as the slope golden does, so no two traces' `goldenTraceData` meet.
Each record case passes the writer the docs pointer line `// ../../GoldenTrace/docs/GoldenTraceFormat-rationale.md`, the path to the format's docs from this folder, so every stored file here carries a pointer that resolves (`GoldenTraceFormat-rationale.md` §3).

| case | tag | what it does |
|---|---|---|
| `BrawlerJoltProjectileGoldenTrace.ScriptCoversEveryTickOnce` | `[GoldenTrace]` | every character has exactly one script row on every tick (`ticksNotCoveredOnce` is 0) |
| `BrawlerJoltProjectileGoldenTrace.MatchesTheRecordedCoreTrace` | `[GoldenTrace]` | runs the scene with the core's owner and compares it with that owner's stored trace (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltProjectileGoldenTrace.MatchesTheRecordedProjectileTrace` | `[GoldenTrace]` | runs the scene with the projectile's owner and compares it with that owner's stored trace (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltProjectileGoldenTrace.SceneHoldsItsEvents` | `[GoldenTrace]` | runs the event log (`observe`), prints it, and checks that a motion-input Hadouken, a held-shortcut Hadouken, a held repeat, three projectiles alive on one tick, a projectile hit, a projectile guard block and a cancelled pair, at least one each; and the forbidden input never occurs: swingPressTicks is 0, as are the swing starts |
| `BrawlerJoltProjectileGoldenTrace.RecordCore` | `[.GoldenRecord]` | hidden; writes the core's two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |
| `BrawlerJoltProjectileGoldenTrace.RecordProjectile` | `[.GoldenRecord]` | hidden; writes the projectile's two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |

The scene also stores the other attack's trace, because its fields move in this scene; that trace names both features,
so it lives in `Attacks/Interaction/` (`InteractionProjectileSceneGoldenTraceTest-rationale.md`).

The event check runs the scene a second time rather than reading a recording, so it fails on today's code, not on
a recorded file.

## 2. The recording

og-brawler-feature-separation task A25b (2026-12-10) recorded the two traces, 309 samples each: the core's 38 fields,
the projectile's 50. Task A0c's unsplit trace of the scene (340 ticks, 309 samples, 120 fields) stays in `GoldenTrace/`
as `BrawlerJoltProjectileGolden.inl` until task G2; the union check compares the stored traces with it
(`GoldenUnionCheckTest-rationale.md`). The recorder requires a repeated run to match the first bit for bit before it
writes.
