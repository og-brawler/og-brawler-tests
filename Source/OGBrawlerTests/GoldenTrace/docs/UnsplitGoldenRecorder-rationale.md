<!-- SPDX-License-Identifier: BUSL-1.1 -->
# UnsplitGoldenRecorder — rationale

Source: `UnsplitGoldenRecorder.h`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A25a (2026-12-10). The body of `goldenTraceUnsplit::UnsplitRecorder::record`
is the scene's own per-character recorder until A25a, moved verbatim. Only its reads of the scene changed: the storage,
the systems and the detections are reached through `scene.`, and the storage's `get` is spelled `template get`, because
`scene` has a dependent type. The `using` of `goldenTraceScene::DetectionLog` keeps the moved line that names it as it
was. Task G2 deletes this file, with the unsplit traces it records.

## 1. What it records

It is the one owner (`GoldenTraceScene-rationale.md` §6) of the six golden tests (the flat, the slope and the four
reference scenes) and of the flat test's coverage count, so their recorded fields, names and order are the ones their
stored `.inl` traces hold. For each character, each field name starting with the character's prefix:

- every body of the composite, in the composite's declaration order, as `body<i>.<name>.position`, `.rotation`,
  `.linearVelocity` and `.angularVelocity`, where `<i>` is the declaration's index in the composite: `body0.WeaponAxis`,
  `body1.GuardAxis`, `body2.Projectile0` to `body4.Projectile2`, `body5.CharacterCapsule`;
- `movement.velocity`, `movement.committedStepDir`, `movement.flags`;
- the radial's initial conditions and state: `radial.initialAimAngle`, `radial.initialAimRotationAxis`,
  `radial.activeAttackSequence`, `radial.currenSequenceId`, `radial.hitTargets0` to `radial.hitTargets2`;
- `machine.currentState`, `machine.activeAttackSequence`;
- each projectile pool slot's `projectile.slot<n>.spawnTick`, `.endTick`, `.endReason`;
- `ringout.flags`, `ringout.respawnAtTick`, and the score system's `ringout.score`;
- the scene's detection counters (`GoldenTraceScene-rationale.md` §2): `hit.meleeHits`, `hit.lastMeleeHitTick`,
  `hit.lastMeleeTarget`, `hit.guardBlocks`, `hit.lastGuardBlockTick`, `hit.projectileHits`, `hit.projectileBlocks`,
  `hit.lastProjectileTick`, `hit.lastProjectileTarget`;
- the inbound hit: `hit.inboundHit`, `hit.inboundGuardBlocked`, `hit.inboundDirection`.

That is 60 fields per character (24 body fields and 36 others), as each stored trace's field list shows.

## 2. Why the body index stays here

The index is the body's position in the composite, so it moves when a feature's bodies leave it. The split owners name
a body by its declaration's name only (`GoldenTraceScene-rationale.md` §6). This owner keeps the index, because the
stored unsplit traces were recorded with it and today's golden tests compare against them unchanged.
