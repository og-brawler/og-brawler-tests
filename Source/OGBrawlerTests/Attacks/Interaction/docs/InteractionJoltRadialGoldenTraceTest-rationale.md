<!-- SPDX-License-Identifier: BUSL-1.1 -->
# InteractionJoltRadialGoldenTraceTest — rationale

Source: `InteractionJoltRadialGoldenTraceTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag.
The scene is the radial scene (`GoldenTraceRadialScenario-rationale.md`); its traces and its other cases are in
`BrawlerJoltRadialGoldenTraceTest-rationale.md`; the event log in `GoldenTraceReferenceScene-rationale.md`.

**Provenance.** og-brawler-feature-separation task A25b (2026-12-10). The case moved here, verbatim and with its name,
from the radial scene's test when that test moved to `Attacks/Radial/`: besides the radial's events it requires the
projectile's counters to be 0, so it reads both features.

## 1. The case

| case | tag | what it does |
|---|---|---|
| `BrawlerJoltRadialGoldenTrace.SceneHoldsItsEvents` | `[GoldenTrace]` | runs the event log (`observe`), prints it, and checks that a swing start of sequences 0, 1 and 4, a follow-up chain, a dual press (restart or queue), a melee hit and a melee guard block, at least one each; and the forbidden inputs never occur: actionIdTicks and heldProjectilePressTicks are 0, as are the Hadouken launches and the projectile spawns |

The case runs the scene rather than reading a recording, so it fails on today's code, not on a recorded file. The
radial scene's recorded events, the other attack's included, are `hadoukenLaunches=0` and `projectileSpawns=0` with
`heldProjectilePressTicks=0` (`[ReferenceScene.events] scene=radial`).
