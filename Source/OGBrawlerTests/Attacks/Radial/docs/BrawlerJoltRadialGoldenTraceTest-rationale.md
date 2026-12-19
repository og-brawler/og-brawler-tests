<!-- SPDX-License-Identifier: BUSL-1.1 -->
# BrawlerJoltRadialGoldenTraceTest — rationale

Source: `BrawlerJoltRadialGoldenTraceTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag. The scene is in
`GoldenTraceRadialScenario-rationale.md`; the event log in `GoldenTraceReferenceScene-rationale.md`; the
harness in `GoldenTraceScene-rationale.md`; the format, metrics and envelope in `GoldenTraceFormat-rationale.md`.

## 1. The cases

The file follows `BrawlerJoltGoldenTraceTest.cpp`: one stored trace, a golden and its envelope, per field owner the
scene stores (`GoldenTraceScene-rationale.md` §6): `BrawlerJoltRadialGoldenCore.inl` with `BrawlerJoltRadialGoldenCoreEnvelope.inl`; `BrawlerJoltRadialGoldenRadial.inl` with `BrawlerJoltRadialGoldenRadialEnvelope.inl`, in this folder. Each pair is included inside a
namespace of its own (`radialGoldenCoreData`, `radialGoldenRadialData`), as the slope golden does, so no two traces' `goldenTraceData` meet.
Each record case passes the writer the docs pointer line `// ../../GoldenTrace/docs/GoldenTraceFormat-rationale.md`, the path to the format's docs from this folder, so every stored file here carries a pointer that resolves (`GoldenTraceFormat-rationale.md` §3).

| case | tag | what it does |
|---|---|---|
| `BrawlerJoltRadialGoldenTrace.ScriptCoversEveryTickOnce` | `[GoldenTrace]` | every character has exactly one script row on every tick (`ticksNotCoveredOnce` is 0) |
| `BrawlerJoltRadialGoldenTrace.MatchesTheRecordedCoreTrace` | `[GoldenTrace]` | runs the scene with the core's owner and compares it with that owner's stored trace (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltRadialGoldenTrace.MatchesTheRecordedRadialTrace` | `[GoldenTrace]` | runs the scene with the radial's owner and compares it with that owner's stored trace (`requireMatchesTheRecordedTrace`): exact by default or with `OG_GOLDEN_MODE=exact`, within the envelope with `bounds` |
| `BrawlerJoltRadialGoldenTrace.RecordCore` | `[.GoldenRecord]` | hidden; writes the core's two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |
| `BrawlerJoltRadialGoldenTrace.RecordRadial` | `[.GoldenRecord]` | hidden; writes the radial's two `.inl` files to `OG_GOLDEN_OUT` (`recordGoldenAndEnvelope`) and prints the event log |

The scene stores the core's and the radial's traces. The fields of the scene's third owner hold one value through the
scene, so it stores no trace for that owner; task A25b's union check proved the values constant from the stored data,
until og-brawler-feature-separation task G2d deleted it.

The scene's event check, `BrawlerJoltRadialGoldenTrace.SceneHoldsItsEvents`, also requires the other attack's
counters to be 0, so it lives in `Attacks/Interaction/` (`InteractionJoltRadialGoldenTraceTest-rationale.md`).

## 2. The recording

og-brawler-feature-separation task A25b (2026-12-10) recorded the two traces, 321 samples each: the core's 38 fields,
the radial's 32. Task A0c's unsplit trace of the scene (400 ticks, 321 samples, 120 fields) stayed in `GoldenTrace/` as
`BrawlerJoltRadialGolden.inl` for A25b's union check, which compared the stored traces with it;
og-brawler-feature-separation task G2d deleted both, and re-ran the two record cases: only each golden's generator line
changed, to its record case's name. The recorder requires a repeated run to match the first bit for bit before it
writes.
