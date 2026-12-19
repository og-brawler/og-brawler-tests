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
- its detection counters, read from its own per-character log (§2): `hit.projectileHits`,
  `hit.projectileBlocks`, `hit.lastProjectileTick`, `hit.lastProjectileTarget`.

That is 25 fields per character. Every field except the bodies keeps the unsplit owner's name, tag and read
(the unsplit trace's, stored by task A0c; its recorder was retired by task A25b); task A25b's union check pinned it
until og-brawler-feature-separation task G2d deleted the check with the unsplit traces.

## 2. Its log

The owner declares a per-character `Log` and its `note` (`GoldenTraceScene-rationale.md` §6). The scene keeps one
`Log` per character and calls `note` each tick between `firePreIntegrate` and `integrateAll` (that file's §2). `note`
reads the character's projectile derived state: each entry of `detectedThisTick` whose outcome is `Hit` or
`BlockedByGuard` adds one to `projectileHits` or `projectileBlocks`, and sets `lastProjectileTick` to the tick and
`lastProjectileTarget` to the character whose root body it struck (`scene.characterIdOfRoot`); any other outcome is
skipped. `record` reads the log through `scene.template logOf<ProjectileGoldenFields>(id)`. The note body is the
projectile half of the scene's former note function, moved unchanged by og-brawler-feature-separation task A25c
(2026-12-10) but for the `scene.` before `characterIdOfRoot`, so every counter value is the one the stored traces hold.
