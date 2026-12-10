<!-- SPDX-License-Identifier: BUSL-1.1 -->
# GoldenTraceRadialScenario — rationale

Source: `GoldenTraceRadialScenario.h`. This file has no guards document: nothing in the header needs a `⛔` tag.
The shared script form, input path and event log are in `GoldenTraceReferenceScene-rationale.md`; the test is
`BrawlerJoltRadialGoldenTraceTest-rationale.md`.

## 1. What the scene holds

The radial scene is melee only: an opening swing of each direction class, one follow-up chain, one dual press, one
swing that hits and one the guard blocks. **The radial's input only**: no row holds the right button with a back
stick, and no stick history makes a quarter arc (the other attack's events, all 0, are in
`InteractionJoltRadialGoldenTraceTest-rationale.md`). 400 ticks (`kSceneTicks`), the flat rig's A and
B, no teleports. Only A attacks.

| tick | A presses | what follows |
|---|---|---|
| 40 (`kBlockedRightSwingTick`) | left button, aim at B, move −Z | right swing (sequence 0); B's guard, aimed at `kGuardBlocksRightSwing` from tick 35, blocks it on tick 64 |
| 90 (`kBlockedLeftSwingTick`) | left button, aim at B, move +Z | left swing (1); B's guard at `kGuardBlocksLeftSwing` from tick 85 blocks it on tick 114 |
| 140 (`kHittingForwardSwingTick`) | left button, aim at B, still | forward swing (4); B dropped its guard at tick 135 and faces away; the swing hits B on tick 158 |
| 260 (`kChainOpeningTick`) | left button, aim at −X, move +Z | right swing (0) |
| 280 (`kChainFollowUpTick`) | the same press again | past 0.3 s of the swing: the right follow-up (2) is queued; it chains on tick 303 |
| 340 (`kDualOpeningTick`) | the same press | right swing (0) |
| 341 | both buttons | swing timer under 0.1 s: the dual press restarts the swing as 4 |

## 2. The events, as recorded

`swingStarts(0,1,2,3,4)=(3,1,0,0,1)`, `followUpChains=1`, `dualPressRestarts=1`, `dualPressQueues=0`,
`meleeHits=1`, `meleeGuardBlocks=2`; `actionIdTicks=0`. The other attack's counters are 0
(`InteractionJoltRadialGoldenTraceTest-rationale.md`).
