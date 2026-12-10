<!-- SPDX-License-Identifier: BUSL-1.1 -->
# InteractionJoltProjectileGoldenTraceTest — rationale

Source: `InteractionJoltProjectileGoldenTraceTest.cpp`. This file has no guards document: nothing in it needs a `⛔`
tag. The scene is the projectile scene (`GoldenTraceProjectileScenario-rationale.md`); its traces and its other cases
are in `BrawlerJoltProjectileGoldenTraceTest-rationale.md`; the event log in `GoldenTraceReferenceScene-rationale.md`.

**Provenance.** og-brawler-feature-separation task A25c (2026-12-10). The case moved here, verbatim and with its name,
from the projectile scene's test in `Attacks/Projectile/`: besides the projectile's events it requires the radial's
swing counters to be 0, so it reads both features. Task A25b moved the radial scene's twin the same way
(`InteractionJoltRadialGoldenTraceTest-rationale.md`).

## 1. The case

| case | tag | what it does |
|---|---|---|
| `BrawlerJoltProjectileGoldenTrace.SceneHoldsItsEvents` | `[GoldenTrace]` | runs the event log (`observe`), prints it, and checks that a motion-input Hadouken, a held-shortcut Hadouken, a held repeat, three projectiles alive on one tick, a projectile hit, a projectile guard block and a cancelled pair, at least one each; and the forbidden input never occurs: swingPressTicks is 0, as are the swing starts |

The case runs the scene rather than reading a recording, so it fails on today's code, not on a recorded file. The
projectile scene's printed events, the other attack's included, are `swingPressTicks=0` and
`swingStarts(0,1,2,3,4)=(0,0,0,0,0)` (`[ReferenceScene.events] scene=projectile`).
