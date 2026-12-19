<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: OldSystems -- RETIRED by og-brawler-feature-separation task A10b: the comparison rig's old-executor template, deleted with the comparison cases. It must NOT resolve -->
<!-- lint-external-ref: BrawlerHitDetectionSystemTest.cpp -- DELETED by og-brawler-feature-separation task A24b: its cases are in Attacks/Radial/RadialHitDetectionSystemTest.cpp and Attacks/Interaction/InteractionHitDetectionSystemTest.cpp. It must NOT resolve -->
# `InteractionHitDetectionSystemsTest.cpp` — rationale

What the file tests and why its rigs look the way they do. The file holds no fence; it carries no tags.

**Provenance.** Written by og-brawler-feature-separation task A10a (2026-12-09), which added the two hit-detection
systems that replaced the old one: `brawlerRadial::HitDetectionSystem` (`RadialHitDetectionSystem.h`)
and `brawlerProjectile::HitDetectionSystem` (`ProjectileHitDetectionSystem.h`). Until task A10b (2026-12-09) this
file's scratch executors were the only place they ran; A10b listed them in `BrawlerComposition::Systems`, deleted the
old system and, with it, this file's comparison cases (§2). A10b's rework 1 added the unregister case (§5).

Task A24b split the file: the case that reads both systems (§4) and the file's history (§2) are here, and the
walk-order and unregister cases (§3, §5) are in `RadialHitDetectionSystemsTest.cpp`, with their rationale. Section
numbers are the original file's.

---

## 1. The rigs

`DetectionAndRouting` builds a scratch executor of the radial system, the projectile system and routing, in that
order, through og-simulation's `systemsFromServices` (og-brawler-feature-separation task S3): the radial and projectile
systems are built from the rig's physics and query fakes, and routing, which takes neither, is default-constructed. It
is the brawler's own list without the two ring-out systems, so its order is the composition's. A10b's rework 1 gave it
this name; under A10a it was named for the comparison (§2).

The melee fakes (`melee::Physics`, `melee::Query`) were copied by A10a from the melee order-swap rig now in
`RadialHitDetectionSystemTest.cpp`. The adapters case (§4) uses them, and so does the unregister case (§5) in
`RadialHitDetectionSystemsTest.cpp`. The query fake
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

## 4. The adapters the systems hold

`HitDetectionSystems.TheNewSystemsHoldTheAdaptersTheExecutorWasGiven` builds the scratch executor and requires each new
system's adapter accessors to return the objects the executor was built from. It is the new systems' pin for
`RadialHitDetectionSystem-guards.md` G-02 and `ProjectileHitDetectionSystem-guards.md` G-02, beside
`HitDetection.ExecutorFiresDetectionWithTheAdaptersItWasConstructedWith`, which pins the radial system since A10b
(it pinned the old system before).
