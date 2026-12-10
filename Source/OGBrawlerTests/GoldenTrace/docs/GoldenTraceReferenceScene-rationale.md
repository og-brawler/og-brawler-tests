<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: guardHeldTicks -- RENAMED by og-brawler-feature-separation task A24b to frozenTicks; named in the rename note. It must NOT resolve -->
# GoldenTraceReferenceScene — rationale

Source: `GoldenTraceReferenceScene.h`. This file has no guards document: nothing in the header needs a `⛔`
tag. The four reference scenes that use it are described in `GoldenTraceCoreScenario-rationale.md`,
`GoldenTraceRadialScenario-rationale.md`, `GoldenTraceProjectileScenario-rationale.md` and
`GoldenTraceInteractionScenario-rationale.md`; the harness they run on is in `GoldenTraceScene-rationale.md`.

## 1. What the header holds

og-brawler-feature-separation task A0c added four reference scenes beside the flat and slope goldens. Each
isolates one feature family (core movement, radial attacks, projectiles, and their interaction) so a later
task that moves one feature can show the other families are unchanged. They share three things, kept here:

- the **script form**, `ScriptRow` (one character, a tick range, an aim, a world move direction, the two attack
  buttons and the hold-guard flag), with `rowAt` and `ticksNotCoveredOnce`;
- the **input path**, `scriptedInputAt`, which turns a row into a `simulatableBrawler::PlayerInput`;
- the **event log**, `observe`, which runs a scene and counts the events each scene's self-check asserts.

The rig is the flat scene's: `goldenTraceScenario::arenaStatics`, `goldenTraceScenario::scenarioStaticData` and
`goldenTraceScene::Scene`, two characters, spawn slots 0 and 1.

## 2. The input path

A row sets `aimDirection`, `moveDirectionWorld`, the buttons and `kInputFlagHoldGuard`; `moveStick` is `(1, 0)`
when the row moves and zero otherwise. `scriptedInputAt` then fills `triggeredActionId` the way the game does: it
calls `simulatableBrawler::resolveTriggeredActionId` with `brawlerAttack::gameMotions()` over the script's own earlier ticks
(`ScriptHistory`, the matcher's history window plus one) and the deadzone `kMotionDeadzone` (0.15, a test value).
No row names an action id. So a motion-input Hadouken is the game's quarter arc and button edge, and a scene that
must have no Hadouken input can assert that the matcher never fired (`actionIdTicks == 0`).

The direction helpers build stick directions relative to an aim: `aimRelative(aim, c, s)` is `c·aim + s·left`, with
`left = up × aim` (`leftOf`). `backOf`, `downBackOf`, `downOf` and `upOf` are the motion steps the arcs name.
`backTurnedLeftOf` and `backTurnedRightOf` are 15° off straight back. 15° is outside the direction classifier's
backpedal cone (`kBackpedalConeHalfAngle`, 10°), so a press there classifies as a side swing and has a follow-up;
and it is inside the back-shortcut step (`kBackShortcutStep`, ±π/8), so `wantsHeldProjectile` holds. That is the
press G-09 is about: the follow-up it would queue is deferred while the held-projectile press is down.

## 3. The event log

`observe` builds its own `goldenTraceScene::Scene` with the radial's and the projectile's field owners (no nudge,
gravity scale 1), steps it tick by tick, and compares each character's machine, radial, radial initial conditions,
projectile pool, ring-out flags and the two owners' logs before and after the step. The hit and block counts come
from those logs (`GoldenTraceScene-rationale.md` §6); the rest are state transitions. The counts:

| count | when it is incremented |
|---|---|
| `attackButtonTicks`, `actionIdTicks`, `heldProjectilePressTicks`, `swingPressTicks` | per character tick: a button is down; the matcher fired; `wantsHeldProjectile`; a button is down and `wantsProjectile` is false (a press that can start a swing) |
| `floorWalkTicks`, `rampTicks`, `plateauTicks` | supported, and moving over the floor off the ramp's footprint, or on the ramp's or the plateau's footprint (`kRampFoot`, `kRampTop`, `kStepEdge`, `kRampHalfExtents`) |
| `frozenTicks` | the movement flags carry `kFlagFrozen`: a held guard roots the character, or the machine is in a stun (`HitFlinch` with a Stun reaction) or in `GuardFlinch` (`brawlerCharacter::directiveOf`). It was `guardHeldTicks` until og-brawler-feature-separation task A24b renamed it, because it counts every freeze, not only a held guard |
| `deaths`, `respawns` | `brawlerRingout::kFlagDead` rises or falls |
| `swingStarts[seq]` | the machine enters `Attacking` with a real sequence |
| `followUpChains`, `dualPressRestarts`, `dualPressQueues` | an `Attacking` sequence changes to 2 or 3; changes to 4 on a dual press; the queue becomes 4 |
| `meleeHits`, `meleeGuardBlocks`, `projectileHits`, `projectileBlocks` | the radial's or the projectile's log counters grow |
| `hadoukenLaunches`, `hadoukenRepeats` | the machine is in `Attacking` on `kHadoukenSequenceSentinel` with zero time in state, from another state or from the sentinel |
| `motionInputHadoukens`, `heldShortcutHadoukens` | that launch's input: the matcher's action id with the left button, or `wantsHeldProjectile` |
| `projectileSpawns`, `mostProjectilesAlive` | a slot's `spawnTick` is this tick; the most live slots over both characters on one tick |
| `projectileCancels`, `cancelledPairs` | a slot ends `CancelledByProjectile`; two characters' slots do so on one tick |
| `hadoukensRightAfterASwing` | a launch at most two ticks after the same character's real swing returned to `Idle` |
| `heldProjectilePressesDeferringAFollowUp` | during a real swing past 0.3 s with nothing queued, a single-button press with `wantsHeldProjectile` whose classified direction has a follow-up, and nothing was queued |
| `sameTickSwingAndProjectileHits` | one target takes a melee hit and a projectile hit on one tick |
| `projectileHitsOnAFlinchingTarget`, `projectileHitsTakingTheOnFlinchRow` | a projectile hit on a target in `HitFlinch` before the step; and the target's inbound reaction that tick is `m_projectileHitOnFlinchReaction`'s kind, which differs from `m_projectileHitReaction`'s |

`printEvents` prints them on one `[ReferenceScene.events]` line. `observe` takes a per-tick callback; the tests pass
none.
