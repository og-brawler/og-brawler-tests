<!-- SPDX-License-Identifier: BUSL-1.1 -->
# GoldenTraceInteractionScenario — rationale

Source: `GoldenTraceInteractionScenario.h`. This file has no guards document: nothing in the header needs a `⛔`
tag. The shared script form, input path and event log are in `GoldenTraceReferenceScene-rationale.md`; the test is
`BrawlerJoltInteractionGoldenTraceTest-rationale.md`.

## 1. What the scene holds

The interaction scene is where the radial attack and the projectile meet: a Hadouken right after a swing ends; a
held-projectile press during a swing, which defers the follow-up (G-09); a target hit by a swing and a projectile on
the same tick; a guard block of each; and a projectile hit on a target already in `HitFlinch` (the on-flinch row).
330 ticks (`kSceneTicks`), the flat rig's A and B, and seven scripted teleports.

| tick | what happens |
|---|---|
| 30 (`kOpeningSwingTick`) | A, aim −X, right swing (0) |
| 52 to 74 (`kDeferringHoldStartTick`, `kDeferringHoldEndTick`) | A holds the right button with the stick 15° off back (`backTurnedLeftOf`): a right-side press, so a follow-up exists, and a held-projectile press, so it is deferred (21 ticks) |
| 73, 74 | the swing ends; the still-held press launches a Hadouken on the next tick (aimed away from B; it expires) |
| 120 (`kBlockedSwingTick`) | A's forward swing at B; B's guard (115 to 175) blocks it on 138 |
| 160 (`kBlockedShotTick`) | A's held-shortcut Hadouken at B; B's guard blocks it on 163 |
| 195 (`kSetUpTick`) | teleports: A to `kShooterMark`, B to `kInterrupterMark`, one metre behind A in the lane x = 2 |
| 207 (`kInterruptingSwingTick`) | B, aim −Z, right swing (0) at A's back |
| 230 (`kLongShotTick`) | A, aim −Z, Hadouken down the lane |
| 231 | B's swing hits A: a knockback, so A enters `HitFlinch` for 0.5 s and the Hadouken commitment is over |
| 232 (`kSlideStopTick`) | A is teleported back to `kShooterMark`, which zeroes the knockback's slide |
| 263 (`kMeetingSwingTick`) | A, out of `HitFlinch`, forward swing (4) |
| 276 (`kMeetingTick`) | teleports: A to `kMeetingShooterMark`, B to `kMeetingTargetMark` one metre ahead of A, in the air beyond the floor's −Z edge and in the projectile's path |
| 281 | A's swing and A's projectile hit B on the same tick |
| 284 (`kReturnTick`) | teleports: both back over the floor, B 1.2 m ahead of A |
| 296, 297 (`kOnFlinchShotTick`) | A's swing ends; A's held-shortcut Hadouken the next tick |
| 298 | it hits B, still in `HitFlinch` from tick 281: the on-flinch row (a knockback) |

## 2. Why the same-tick hit needs the interrupt and the teleports

With two characters, the swing and the projectile that hit one target on one tick are the other character's. A
Hadouken starts only from `Idle`, and no swing starts during its commitment (`kHadoukenCommitmentSeconds`, 0.74167 s,
45 ticks). A swing hits no earlier than its first damaging key, 0.3 s (18 ticks) after it starts. So, left alone, the
earliest swing hit is 63 ticks after the launch, and the projectile lives 0.875 s (52 ticks). The commitment has to end
early: an inbound hit puts the shooter in `HitFlinch` from any state, and a side swing's knockback (speed 20, against
`launchDecel` 40) holds it there 0.5 s (30 ticks). The shooter's swing then lands 51 ticks after the launch, inside the
projectile's life.

By then the projectile is about 7.4 m down the lane from where A stood, past the floor's −Z edge (the floor
is 6 m long). The meeting therefore happens in the
air: both characters are teleported there five ticks before the hit (they fall about 3 cm) and back onto the floor
three ticks after it. A teleport zeroes the character's velocity, which is also how tick 232 stops A's knockback
slide. Projectiles ignore the world's statics, so the lane needs no floor.

The marks (`kShooterMark` and the others) were found by a scratch survey of the scene: the meeting marks put B one
metre ahead of A, on the tick the projectile reaches B. `kStandingHeight` (1.06 m) is the capsule's resting height
over the floor in this rig.

## 3. The events, as recorded

`hadoukensRightAfterASwing=2` (ticks 74 and 297), `heldProjectilePressesDeferringAFollowUp=21`,
`sameTickSwingAndProjectileHits=1`, `meleeGuardBlocks=1`, `projectileBlocks=1`, `projectileHitsOnAFlinchingTarget=1`,
`projectileHitsTakingTheOnFlinchRow=1`; also `meleeHits=2`, `projectileHits=2`, `hadoukenLaunches=4`,
`swingStarts(0,1,2,3,4)=(2,0,0,0,2)`.
