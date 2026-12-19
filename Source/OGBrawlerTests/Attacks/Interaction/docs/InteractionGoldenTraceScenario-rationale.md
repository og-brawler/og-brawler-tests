<!-- SPDX-License-Identifier: BUSL-1.1 -->
# InteractionGoldenTraceScenario — rationale

Source: `InteractionGoldenTraceScenario.h`. This file has no guards document: nothing in the header needs a `⛔`
tag. It holds the flat scene's script: the tick constants, `kInputScript`, and `scriptRowAt` and `inputAt`, which
read it. They stay in namespace `goldenTraceScenario`, with the arena, the characters and the directions they use
(`GoldenTraceScenario.h`, `GoldenTraceScenario-rationale.md`). The harness that runs the scenario is described in
`BrawlerJoltGoldenTraceTest-rationale.md`.

**Provenance.** og-brawler-feature-separation task A25c (2026-12-10) moved the script here from
`GoldenTraceScenario.h`, verbatim: it swings and fires projectiles, so it names both attacks. The sections below
moved with it from that file's docs (its §3 to §5).

## 1. The script

Two characters, A and B (`GoldenTraceScenario-rationale.md` §3). The
script (`kInputScript`) gives every character exactly one row on every one of the 600 ticks. Each row
holds an aim, a move direction, a stick, the two attack buttons, a triggered action id and the
hold-guard flag. The schedule, with the ticks the recorded trace shows:

| ticks | what is scripted | what the trace shows |
|---|---|---|
| 1–25 | both fall from 1.5 m and land | hover at 1.06 m by tick 24 |
| 40 | A swings right at B; B holds guard aimed 0.6 rad right of A | B's guard blocks at tick 64; A enters GuardFlinch |
| 90 | A swings left; B's guard is aimed 0.6 rad to the other side | blocked at tick 114 |
| 140 | A swings right; B aims away | hit at tick 164: knockback backward (`hitDirectionXY` = (−1, 0) as the trace records it, in the (forward, right) chart; the live value in the native (forward, left) chart is its mirror, the same (−1, 0) up to the sign of the zero) |
| 164–238 | — | B slides off the ledge, falls, and dies at tick 238 (respawn tick 358) |
| 185–334 | A walks forward | up the ramp, along the plateau, down the step; stops at forward ≈ 22.415 m |
| 358 | — | B respawns at its spawn point and lands |
| 390 | A swings overhead; B aims away | hit at tick 408: stun |
| 462 | B fires a projectile at A; A holds guard facing B | blocked by A's guard at tick 466 |
| 518, 522 | A starts an overhead, B fires again | A is attacking, so its guard is off: the projectile hits A at tick 527 |

The guard aims are the two sides of `wouldGuardBlock`: the attacker 0.6 rad off the guard's forward,
inside the outer shield angle and outside the middle section, once on each side
(`kGuardBlocksRightSwing`, `kGuardBlocksLeftSwing`).

## 2. Why these numbers

- **The knockback swing is a right swing.** It knocks B backward, toward the ledge 1 m away. A left
  swing knocks B forward across the floor, and B stops hanging on the far edge.
- **The walk ends at forward ≈ 22.415 m,** 0.6 m past the step: the character's ground probe (radius
  0.41 m) must clear the plateau's edge before it settles on the floor.

## 3. Coverage

`BrawlerJoltGoldenTrace.ScenarioCoversEveryScriptedMechanic` counts, from the trace in the legacy
frame, every mechanic above and requires each. The counts at record time: 121 walking ticks, 47 on the
ramp, 29 on the plateau, 4 sampled ticks of the step descent, 2 right, 1 left and 2 overhead swings,
2 projectiles, 1 guard block of each swing side, 1 projectile blocked and 1 that hit, 3 hit-flinches,
16 knockback ticks, 141 ticks off the ledge, 1 death and 1 respawn. The detectors' own counts agree:
2 melee hits, 2 guard blocks, 1 projectile hit and 1 projectile block.

The brawler has **no dash**: `brawlerMovementSimulation::StaticData` carries `dashSpeed`, `dashTicks`
and `dashCancelTick`, but nothing reads them and no input selects a dash. So the scenario cannot
exercise it and leaves it out.

Only the cadence movement model sets `committedStepDir`. Under the shipped model (continuous
accel/brake) the only write is the reset to zero on the spawn and respawn teleports, so that planar
field is recorded as zero throughout. The inbound hit direction is the planar field the trace
does exercise.
