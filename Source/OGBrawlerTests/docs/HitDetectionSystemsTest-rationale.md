<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `HitDetectionSystemsTest.cpp` — rationale

What the file tests and why its rigs look the way they do. The file holds no fence; it carries no tags.

**Provenance.** Written by og-brawler-feature-separation task A10a (2026-12-09), which added the two hit-detection
systems that replace `brawlerHitDetection::System`: `brawlerRadial::HitDetectionSystem` (`RadialHitDetectionSystem.h`)
and `brawlerProjectile::HitDetectionSystem` (`ProjectileHitDetectionSystem.h`). A10a lists them in no production
executor; this file's scratch executors are the only place they run until task A10b lists them and deletes the old
system.

---

## 1. The rigs

The two rigs are copies of the rigs that test the old system: the melee order-swap rig of
`BrawlerHitDetectionSystemTest.cpp` and the projectile rig of `BrawlerProjectileHitDetectionTest.cpp`, with their fakes.
Those files are unchanged; they are copied rather than shared because A10a edits no existing test.

Each copy is a template over the systems it runs:
* `OldSystems` builds the old executor exactly as the original rigs do: the old system and routing, through the
  executor's `std::piecewise_construct` constructor.
* `NewSystems` builds the scratch executor: the radial system, the projectile system and routing, in that order,
  through og-simulation's `systemsFromServices` (og-brawler-feature-separation task S3). The radial and projectile
  systems are built from the rig's physics and query fakes; routing, which takes neither, is default-constructed.

The copies add one thing to the originals: a log. After every phase (each systems pass and each round of
integrates) the rig appends one line: the phase and tick, every call the query fake received since the last line
(overlaps with their volumes, sweeps, parent transforms with the position's float bits), and for each brawler its
radial hits, guard block and guard hits, its projectile slots' detection outcomes, and its inbound-hit slice. Floats
are written as their bit patterns, so two logs are equal only if every value is bit-identical. The scenes' own
observations (machine states, slot end ticks and reasons, routed hits) are kept as a second string, the outcome.

---

## 2. The comparison with the old system

Task A10b deletes the old system, and these cases with it: they compare the new systems with the old one, so they have
nothing to compare once the old one is gone. Each case is named `HitDetectionSystems.SameAsTheOldSystem.<scene>` and
runs one scene of the two original files once per executor, then requires both runs' logs and outcomes to be equal.
Each also requires the old run's log to contain the event the scene exists for, so an equal pair of empty logs cannot
pass:

| case | scene of the original file | the event it must see |
|---|---|---|
| `HitDetectionSystems.SameAsTheOldSystem.MeleeStunExitInBothOrders` | `HitDetection.StunExitTickOutcomeIsIndependentOfIntegrateOrder` (the dry run and both arms) | a guard block |
| `HitDetectionSystems.SameAsTheOldSystem.MeleeGuardTurnedOnTheContactTick` | `HitDetection.DetectionSeesThisTicksGuardTransform` | a guard block |
| `HitDetectionSystems.SameAsTheOldSystem.MeleeGuardBlockLiveAndReplay` | `HitDetection.GuardBlockRoutesThroughTheInboundSlice` (live and replay) | the block on the attacker's inbound slice |
| `HitDetectionSystems.SameAsTheOldSystem.MeleeDetectionRunsOnlyInThePreIntegratePass` | `HitDetection.ExecutorFiresDetectionWithTheAdaptersItWasConstructedWith` | a registered hit |
| `HitDetectionSystems.SameAsTheOldSystem.MeleeTargetUnregisteredMidSwing` | none: added by A10a's rework 1 (below) | the radial overlap after the unregister, with no hit |
| `HitDetectionSystems.SameAsTheOldSystem.ProjectileStunExitInBothOrders` | `HitDetection.Projectile.StunExitTickOutcomeIsIndependentOfIntegrateOrder` | a projectile hit |
| `HitDetectionSystems.SameAsTheOldSystem.ProjectileTheTickAfterTheStunExit` | `HitDetection.Projectile.TheTickAfterTheStunExitBlocksInBothOrders` | a projectile block |
| `HitDetectionSystems.SameAsTheOldSystem.ProjectileCancelInBothOrders` | `HitDetection.Projectile.CancelEndsBothShotsOnTheSameTickInBothOrders` (both orders, with and without the target) | a cancel |
| `HitDetectionSystems.SameAsTheOldSystem.ProjectileHardResync` | `HitDetection.Projectile.AShotEndingOnThePreJumpTickIsRoutedOnceAcrossAHardResync` | a projectile hit |
| `HitDetectionSystems.SameAsTheOldSystem.ProjectileClosedFormPosition` | `HitDetection.Projectile.ThePassQueriesTheShotAtItsClosedFormPositionOnTheStepsOwnTick` (Normal and Skip) | the shot's volume placed |
| `HitDetectionSystems.SameAsTheOldSystem.ProjectileUnintegratedShooter` | `HitDetection.Projectile.AnUnintegratedShooterRoutesItsShotOnce` (both sections) | a projectile hit |

Every scene of the two files that runs the old system is here. The original files' other cases do not run it:
`HitDetection.FiresBeforeTraitSeesTheExecutorOrder` checks a trait at compile time, and the five guard-entry cases of
`BrawlerProjectileHitDetectionTest.cpp` call `detectProjectileHits` directly.

**The unregister scene.** No scene of the two original files unregisters a character, so the radial system's
`onCharacterUnregistered`, which erases the leaving id from its root-to-id map, ran in no case. A10a's rework 1 adds
`HitDetectionSystems.SameAsTheOldSystem.MeleeTargetUnregisteredMidSwing` on the melee rig. The attacker presses on
tick 0; after tick 0's integrate, post-integrate and the pre-integrate for tick 1, the target is unregistered from the
executor and then removed from storage (in that order, because routing's `onCharacterUnregistered` reads the leaving
brawler from the view). The query fake goes on reporting the target's root body (21) in the radial overlap. In the
pre-integrate for tick 2 the swing is damaging and the radial volume is queried, so the root reaches the id lookup: an erased root resolves `SimCharacterId::None` and is skipped
(`RadialHitDetection-guards.md` G-10), and the attacker has no hit. The scene's log line
`pre 2 radial overlaps: 1, attacker hits: 0` is the event it must see. A newcomer, id 2, is then registered on the same
root body, and in the pre-integrate for tick 3 the old run must log a hit on it (`hits:[t2 r21 `). The logged slices and the
outcome (the attacker's ledger and hit count after each pass) cover only the brawlers still in storage. With the erase
replaced by `++it` (the review's mutant M3), the new run resolves the stale id 1 on tick 2 and the case fails.

**The query fakes' calls stand for the mocks' `sweepCalls`.** No scene that runs the old system uses
`brawlerTestMocks::MockSpatialQueryAdapter`; the two rigs have their own query fakes. Their calls (every overlap with
its volumes, every sweep, every parent transform) go into the log in order, which is what a sweep-call record would
compare. Neither system sweeps.

**Why the logs can be equal at all.** The new radial system fires first and the projectile system second, so the
scratch executor makes the old system's two passes in the old order: every melee query for every attacker, then
every projectile query. Both walks read the attackers in ascending id. Routing is the same object type in both.

---

## 3. The walk order (B7)

`HitDetectionSystems.TheRadialSystemWalksTheAttackersInAscendingId` registers three brawlers in descending id (2, 1, 0),
each with its own radial query volume, and requires first that the storage walks them in an order that is not
ascending; otherwise the case could not tell a sorted walk from an unsorted one. All three press a swing on tick 0. On
every pre-integrate pass the radial system's overlaps, mapped back to the attacker each volume belongs to, must be in
ascending id, and at least one pass must query all three. The case runs only the new systems.

---

## 4. The adapters the systems hold

`HitDetectionSystems.TheNewSystemsHoldTheAdaptersTheExecutorWasGiven` builds the scratch executor and requires each new
system's adapter accessors to return the objects the executor was built from. It is the new systems' pin for
`RadialHitDetectionSystem-guards.md` G-02 and `ProjectileHitDetectionSystem-guards.md` G-02, as
`HitDetection.ExecutorFiresDetectionWithTheAdaptersItWasConstructedWith` is the old system's, and it stays when A10b
deletes §2's cases.
