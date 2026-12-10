<!-- SPDX-License-Identifier: BUSL-1.1 -->
# ProjectileGoldenFields — rationale

Source: `ProjectileGoldenFields.h`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A25a (2026-12-10), the recorder split by owner (design §8 item 6).

## 1. What it records

`projectileGolden::ProjectileGoldenFields` is the projectile's field owner (`GoldenTraceScene-rationale.md` §6 in
`GoldenTrace/docs/`). For each character, each field name starting with the character's prefix:

- the pool's three bodies, from `brawlerProjectileSimulation::SubSimulation`'s `PhysicsDeclarations`:
  `body.Projectile0.*` to `body.Projectile2.*` (position, rotation, linear and angular velocity);
- each pool slot's `projectile.slot<n>.spawnTick`, `.endTick`, `.endReason`;
- its detection counters, read from the scene's per-character detection log: `hit.projectileHits`,
  `hit.projectileBlocks`, `hit.lastProjectileTick`, `hit.lastProjectileTarget`.

That is 25 fields per character. Every field except the bodies keeps the unsplit owner's name, tag and read
(the unsplit trace's, stored by task A0c; its recorder was retired by task A25b); the union check pins it
(`GoldenUnionCheckTest-rationale.md`).

The counters are the scene's: the scene notes them each tick, before integration, and this owner only reads them. Task
A25c moves the noting into the owners.
