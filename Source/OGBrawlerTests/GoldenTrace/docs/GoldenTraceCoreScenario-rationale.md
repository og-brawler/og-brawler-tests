<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: guardHeldTicks -- RENAMED by og-brawler-feature-separation task A24b to frozenTicks; named in the rename note. It must NOT resolve -->
# GoldenTraceCoreScenario — rationale

Source: `GoldenTraceCoreScenario.h`. This file has no guards document: nothing in the header needs a `⛔` tag.
The shared script form, input path and event log are in `GoldenTraceReferenceScene-rationale.md`; the test is
`BrawlerJoltCoreGoldenTraceTest-rationale.md`.

## 1. What the scene holds

The core scene is movement, guard and ring-out with **no attack button and no Hadouken input on any tick**, so it
pins the features a later task leaves in the core while the attack features move out. 440 ticks
(`kSceneTicks`), characters A and B of the flat rig, spawn slots 0 and 1 at `kSpawnA` and `kRespawnB`, no teleports.

| ticks | A | B |
|---|---|---|
| 1 to 29 | aims at B, still | aims at A, still (1 to 19); holds guard (20 to 120) |
| 30 to 200 (`kWalkStartTick`, `kWalkEndTick`) | aims and walks along the arena (−Z): over the floor, up the ramp, over the plateau and down its step | — |
| 121 to 260 (`kRunOffStartTick`, `kRunOffEndTick`) | aims at B, still | aims and walks +X, off the floor's edge; falls |
| 261 to 440 | aims at B, still | aims at A, still |

## 2. The events, as recorded

From the event log of the recorded run (`[ReferenceScene.events] scene=core`): `floorWalkTicks=90`,
`rampTicks=52`, `plateauTicks=29`, `frozenTicks=101` (`guardHeldTicks` until A24b; the scene has no attack, so every
frozen tick is a held guard's), `deaths=1` (B, tick 272, below the kill plane),
`respawns=1` (B, tick 392: 120 ticks later, `respawnDelayTicks`, at `kRespawnB`). Every attack count is 0:
`attackButtonTicks`, `actionIdTicks`, `heldProjectilePressTicks`, `swingStarts`, `hadoukenLaunches`.

The flat golden rings B out with a knockback; this scene walks B off the edge instead, because a knockback needs an
attack.
