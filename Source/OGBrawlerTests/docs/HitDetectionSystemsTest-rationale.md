<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: OldSystems -- RETIRED by og-brawler-feature-separation task A10b: the comparison rig's old-executor template, deleted with the comparison cases. It must NOT resolve -->
# `HitDetectionSystemsTest.cpp` — rationale

What the file tests and why its rigs look the way they do. The file holds no fence; it carries no tags.

**Provenance.** Written by og-brawler-feature-separation task A10a (2026-12-09), which added the two hit-detection
systems that replaced the old one: `brawlerRadial::HitDetectionSystem` (`RadialHitDetectionSystem.h`)
and `brawlerProjectile::HitDetectionSystem` (`ProjectileHitDetectionSystem.h`). Until task A10b (2026-12-09) this
file's scratch executors were the only place they ran; A10b listed them in `BrawlerComposition::Systems`, deleted the
old system and, with it, this file's comparison cases (§2). A10b's rework 1 added the unregister case (§5).

---

## 1. The rigs

`DetectionAndRouting` builds a scratch executor of the radial system, the projectile system and routing, in that
order, through og-simulation's `systemsFromServices` (og-brawler-feature-separation task S3): the radial and projectile
systems are built from the rig's physics and query fakes, and routing, which takes neither, is default-constructed. It
is the brawler's own list without the two ring-out systems, so its order is the composition's. A10b's rework 1 gave it
this name; under A10a it was named for the comparison (§2).

The melee fakes (`melee::Physics`, `melee::Query`) were copied by A10a from the melee order-swap rig of
`BrawlerHitDetectionSystemTest.cpp`. The adapters case (§4) and the unregister case (§5) use them. The query fake
reports the target's capsule (root body 21) on every radial overlap while `weaponOverlapsTarget` is set, adds the
target's guard body while the guard shape is enabled, and counts the radial overlaps in `radialOverlapCalls`. A10b's
rework 1 removed the call record A10a had added to it, with its bit-pattern helpers and the includes only the deleted
comparison used: only the comparison's logs read them. The walk-order case (§3) has its own query fake,
`walkOrder::Query`, which records the attacker each radial overlap belongs to.

---

## 2. The comparison with the old system (deleted by og-brawler-feature-separation task A10b)

Until A10b this file held 11 cases named `HitDetectionSystems.SameAsTheOldSystem.<scene>`, which ran
each scene of `BrawlerHitDetectionSystemTest.cpp` and `BrawlerProjectileHitDetectionTest.cpp` that ran the old hit
detection system once through the old executor and once through the new systems' scratch executor, and required both
runs' bit-pattern logs and outcomes to be equal, and the old run's log to hold the event the scene exists for. A10b
deleted them with the old system, as A10a planned: with the old system gone they have nothing to compare. Their rig
(`OldSystems`, the trace helpers and the copied melee and projectile scenes) went with them. The per-case table, with
the event each case had to see, is in A10a's impl notes in the initiative workspace (§6), outside this repository.

What they proved stays proved for the tree they ran on: the new systems reproduced the old system's detection logs,
query calls and routing results bit for bit. A10b's own control is the detection log of the whole `[@og]` suite,
identical before and after the switch. One of them, the unregister scene added by A10a's rework 1, was the only case
that unregisters a character while the radial system runs; A10b's rework 1 brought its scene back as a one-system
case (§5).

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
`RadialHitDetectionSystem-guards.md` G-02 and `ProjectileHitDetectionSystem-guards.md` G-02, beside
`HitDetection.ExecutorFiresDetectionWithTheAdaptersItWasConstructedWith`, which pins the radial system since A10b
(it pinned the old system before).

---

## 5. A target unregistered mid-swing

`HitDetectionSystems.TheRadialSystemForgetsATargetUnregisteredMidSwing` pins the radial system's
`onCharacterUnregistered`, which erases the leaving id from its root-to-id map. No other case unregisters a character
while the radial system runs.

The scene is A10a's rework-1 unregister scene, on `DetectionAndRouting` alone:
1. Brawler 0 (root 20) owns the radial volume; brawler 1 (root 21) carries the guard bindings of the melee rig. Both
   are registered, and the executor fires a pre-integrate pass for tick 0.
2. Tick 0: brawler 0 presses a swing and brawler 1 presses nothing; post-integrate, then pre-integrate for tick 1.
3. Brawler 1 is unregistered from the executor, then removed from storage. The executor goes first because routing's
   `onCharacterUnregistered` reads the leaving brawler from the view.
4. The query fake keeps reporting root 21. Tick 1: the swing is damaging, and the pre-integrate pass for tick 2 issues
   exactly one radial overlap; the case `REQUIRE`s that count, which shows the swing reached detection (the overlap is
   issued only past the radial's swing gate, `RadialHitDetection-guards.md` G-01, its three-target cap, G-09, and its
   damaging-segment check). The erased root resolves to no
   character and is skipped (`RadialHitDetection-guards.md` G-10), so the attacker has no hit.
5. A newcomer, id 2, is registered on root 21. Tick 2: the pre-integrate pass for tick 3 issues one radial overlap,
   and the attacker has one hit, on target 2 at root 21; the newcomer's inbound slice records the hit.

The expected values are the old system's, recorded when A10a's comparison case ran this scene through the old and the
new executors with equal logs (A10a's rework-1 notes and verbose log, in the initiative workspace): after each of the
three passes the attacker's ledger and hit count read `ledger: 0 0 0 hits 0; `, `ledger: 0 0 0 hits 0; ` and
`ledger: 0 0 0 hits 1; ` (the case compares `melee::attackerOutcome` with these strings); the log lines
`pre 2 radial overlaps: 1, attacker hits: 0` and `pre 3 radial overlaps: 1, attacker hits: 1`; the pre-3 hit
`[t2 r21 …]`; and the newcomer's `inbound:hit1`. A map that keeps the erased entry resolves root 21 to the stale id 1
in step 4: the attacker gets a hit there and has id 1 in its ledger after step 5, and the case fails.
