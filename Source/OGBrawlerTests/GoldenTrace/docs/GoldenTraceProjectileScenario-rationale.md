<!-- SPDX-License-Identifier: BUSL-1.1 -->
# GoldenTraceProjectileScenario — rationale

Source: `GoldenTraceProjectileScenario.h`. This file has no guards document: nothing in the header needs a `⛔`
tag. The shared script form, input path and event log are in `GoldenTraceReferenceScene-rationale.md`; the test is
`BrawlerJoltProjectileGoldenTraceTest-rationale.md`.

## 1. What the scene holds

The projectile scene is Hadoukens only: a motion-input Hadouken, a held-shortcut Hadouken with a held repeat,
three projectiles alive at once, one hit, one guard block and one pair that cancels. **No press starts a swing**:
every button press is a Hadouken press (`wantsProjectile`). 340 ticks (`kSceneTicks`), the flat rig's A and B, no
teleports.

| tick | press | what follows |
|---|---|---|
| 30 to 35 (`kMotionStartTick`, `kMotionPressTick`) | A, aim at B: stick back, down-back, down, then the left button | the matcher fires the Hadouken (a motion input); B's guard (30 to 70) blocks it on tick 39 |
| 100 to 148 (`kHeldStartTick`, `kHeldEndTick`) | A holds the right button with the stick back | held-shortcut Hadouken on 100, hits B on 106; out of commitment on 145, the still-held press repeats it; B's guard (140 to 170) blocks that one on 151 |
| 200 to 248 (`kPairedHeldStartTick`, `kPairedHeldEndTick`) | A, aim at −X (away from B), holds the shortcut | Hadouken on 200, repeat on 245: A has two alive |
| 246 (`kThirdShotTick`) | B, aim +X (away from A), shortcut | B's projectile: three alive on one tick |
| 320 (`kCancelTick`) | A and B shoot at each other | the two projectiles cancel on tick 321 |

## 2. Why three alive needs both characters

A Hadouken commits its character for `kHadoukenCommitmentSeconds` (0.74167 s, 45 ticks at 60 Hz) and a
projectile lives 0.875 s (52 ticks). A second launch is possible only after the commitment, or after a hit ends it
early: the machine leaves `Attacking` for `HitFlinch`, and the character can launch again when the flinch ends. The
shortest flinch the shipped reaction rows give is a knockback's dwell, `knockbackSpeed / launchDecel` with
`launchDecel` 40: 0.5 s (30 ticks) for a side swing's row, and 0.44725 s (about 27 ticks) for the projectile's
on-flinch row, which only a character already flinching takes. So a relaunch takes about 30 ticks or more, two of them
outlast a projectile's life, and one character has at most two projectiles alive at once. The scene's three are A's
two and B's one.

## 3. The events, as recorded

`motionInputHadoukens=1`, `heldShortcutHadoukens=7`, `hadoukenLaunches=6`, `hadoukenRepeats=2`,
`projectileSpawns=8`, `mostProjectilesAlive=3`, `projectileHits=1`, `projectileBlocks=2`, `projectileCancels=2`,
`cancelledPairs=1`; `swingPressTicks=0`, `swingStarts(0,1,2,3,4)=(0,0,0,0,0)`.
