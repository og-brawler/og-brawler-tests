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
- its detection counters, read from the scene's per-character detection log: `hit.meleeHits`, `hit.lastMeleeHitTick`,
  `hit.lastMeleeTarget`, `hit.guardBlocks`, `hit.lastGuardBlockTick`.

That is 16 fields per character. Every field except the body keeps the unsplit owner's name, tag and read
(the unsplit trace's, stored by task A0c; its recorder was retired by task A25b); the union check pins it
(`GoldenUnionCheckTest-rationale.md`).

The counters are the scene's: the scene notes them each tick, before integration, and this owner only reads them. Task
A25c moves the noting into the owners.
