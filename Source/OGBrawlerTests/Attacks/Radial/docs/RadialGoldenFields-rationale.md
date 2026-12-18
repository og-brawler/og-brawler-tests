<!-- SPDX-License-Identifier: BUSL-1.1 -->
# RadialGoldenFields — rationale

Source: `RadialGoldenFields.h`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A25a (2026-12-10), the recorder split by owner (design §8 item 6).

## 1. What it records

`radialGolden::RadialGoldenFields` is the radial's field owner (`GoldenTraceScene-rationale.md` §6 in
`GoldenTrace/docs/`). For each character, each field name starting with the character's prefix:

- the weapon's body, from `dAttackRadialSimulation::SubSimulation`'s `PhysicsDeclarations`: `body.WeaponAxis.*`
  (position, rotation, linear and angular velocity);
- its initial conditions and state: `radial.initialAimAngle`, `radial.initialAimRotationAxis`,
  `radial.activeAttackSequence`, `radial.currenSequenceId`, `radial.hitTargets0` to `radial.hitTargets2`;
- its detection counters, read from its own per-character log (§2): `hit.meleeHits`, `hit.lastMeleeHitTick`,
  `hit.lastMeleeTarget`, `hit.guardBlocks`, `hit.lastGuardBlockTick`.

That is 16 fields per character. Every field except the body keeps the unsplit owner's name, tag and read
(the unsplit trace's, stored by task A0c; its recorder was retired by task A25b); task A25b's union check pinned it
until og-brawler-feature-separation task G2d deleted the check with the unsplit traces.

## 2. Its log

The owner declares a per-character `Log` and its `note` (`GoldenTraceScene-rationale.md` §6). The scene keeps one
`Log` per character and calls `note` each tick between `firePreIntegrate` and `integrateAll` (that file's §2). `note`
reads the character's radial derived state: each hit in `getHitsThisTick()` adds one to `meleeHits` and sets
`lastMeleeHitTick` to the tick and `lastMeleeTarget` to the hit's `targetId`; `getGuardBlockedThisTick()` adds one to
`guardBlocks` and sets `lastGuardBlockTick`. `record` reads the log through `scene.template
logOf<RadialGoldenFields>(id)`. The note body is the radial half of the scene's former note function, moved unchanged
by og-brawler-feature-separation task A25c (2026-12-10), so every counter value is the one the stored traces hold.
