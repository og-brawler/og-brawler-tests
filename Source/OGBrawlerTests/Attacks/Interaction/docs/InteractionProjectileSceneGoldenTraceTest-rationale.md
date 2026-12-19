<!-- SPDX-License-Identifier: BUSL-1.1 -->
# InteractionProjectileSceneGoldenTraceTest — rationale

Source: `InteractionProjectileSceneGoldenTraceTest.cpp`. This file has no guards document: nothing in it needs a `⛔`
tag. The scene is the projectile scene (`GoldenTraceProjectileScenario-rationale.md`); its core and projectile traces
and its other cases are in `BrawlerJoltProjectileGoldenTraceTest-rationale.md`; the harness in
`GoldenTraceScene-rationale.md`; the format in `GoldenTraceFormat-rationale.md`.

**Provenance.** og-brawler-feature-separation task A25b (2026-12-10), the goldens per feature, by the lead's ruling 1.

## 1. Why the projectile scene stores the radial's trace

A scene stores the trace of every owner with a field that moves in the scene's unsplit trace. The projectile scene
has no swing, yet eight of the radial's fields move in it: each character's `body0.WeaponAxis.position` and
`.rotation`, `radial.currenSequenceId` and `radial.activeAttackSequence`. The weapon body follows the capsule every
tick, as in the core scene (`RadialCoreSceneGoldenTraceTest-rationale.md` §1), and `radial.currenSequenceId` goes from
0 to the invalid sequence on tick 1. `radial.activeAttackSequence` changes between the invalid sequence and
`brawlerRadial::kOtherAttackStarted` (the invalid sequence minus 1): whenever the projectile starts, the attack
machine's `integrate3` writes the radial's marker through `brawlerRadial::onOtherStarted` (the pairing assert in
`DAttackMachineSimulation.h`), and the field returns to the invalid sequence when that attack ends. A's value changes
at ticks 35, 80, 100, 190, 200, 290 and 320, and B's at 246, 291 and 320.

A trace lives in the folder named by the features of the scene's script and of the trace's owner together: this scene's
script is the projectile's and the trace is the radial's, so it lives here.

## 2. The cases

The stored trace is `BrawlerJoltProjectileGoldenRadial.inl` with `BrawlerJoltProjectileGoldenRadialEnvelope.inl`, in
this folder, included inside `projectileSceneGoldenRadialData`. Each record case passes the writer the docs pointer line `// ../../GoldenTrace/docs/GoldenTraceFormat-rationale.md`, the path to the format's docs from this folder, so every stored file here carries a pointer that resolves (`GoldenTraceFormat-rationale.md` §3).

| case | tag | what it does |
|---|---|---|
| `BrawlerJoltProjectileSceneRadialGoldenTrace.MatchesTheRecordedRadialTrace` | `[GoldenTrace]` | runs the projectile scene with the radial's owner and compares it with the stored trace (`requireMatchesTheRecordedTrace`), in the mode `OG_GOLDEN_MODE` names |
| `BrawlerJoltProjectileSceneRadialGoldenTrace.RecordRadial` | `[.GoldenRecord]` | hidden; writes the two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) |

## 3. The recording

Task A25b recorded it: 309 samples, 32 fields (16 per character), 8 envelope runs. A25b's union check compared it, with
the scene's core and projectile traces, against the scene's unsplit trace, until og-brawler-feature-separation task G2d
deleted both. G2d re-ran the record case: only the golden's generator line changed, to
`BrawlerJoltProjectileSceneRadialGoldenTrace.RecordRadial`.
