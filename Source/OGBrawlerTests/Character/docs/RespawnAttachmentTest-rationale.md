<!-- SPDX-License-Identifier: BUSL-1.1 -->
# RespawnAttachmentTest — rationale

Source: `RespawnAttachmentTest.cpp`. Added by task A0b of the og-brawler-feature-separation initiative (design rev 3, §5.9,
"Declaring a hidden edge"). It pins hidden edges E2 and E3 of the design's table: the guard and the weapon attach to the capsule by reading the
capsule's body transform, so where they attach depends on whether movement has already moved the capsule this tick.

## 1. The edges

`SimulatableBrawler::integrate` runs its seven sub-simulations in a fixed order: since task A23, one call to og-simulation's
`integrateSubSimulations` over the list `simulatableBrawler::SubSimulations` (`SimulatableBrawlerTypes.h`):
ground sample (since task P3; it writes no body), machine, guard, projectile, radial, ring-out, movement. The guard reads
the capsule's transform (the parent read in `dAttackGuardSimulation::integrate`) and writes its own body (the same
function's `setBodyTransform`); the radial does the same for the weapon (`DAttackRadialSimulation.h:446`, `:450`). Movement
writes the capsule: on a teleport tick it writes the teleport pose (`BrawlerMovementSimulation.h:780`), and on every tick
where it drives the body it writes the integrated pose (`:924`). A ring-out respawn is a teleport: when `respawnIsDue`, the
ring-out block writes the spawn point into movement's initial conditions (`BrawlerRingoutSimulation.h:257`, `:264`), and
movement consumes it in the same tick.

Because guard and radial run before movement, they read the capsule as the previous tick left it. On a respawn tick that is
the pre-teleport position: the guard and weapon are written one tick away from the capsule, where it died. On a normal tick
movement writes the capsule back to the translation it already has, so the same order puts both at the capsule. A carve-out
that moves the guard or the radial after movement would leave every normal tick unchanged and change only the respawn tick;
the goldens might not cover it. This test makes it a named failure.

## 2. The rig

The test runs the flat golden scenario on `callJournal::Scene` (see `JournalingAdapter-rationale.md`). Before each step it
records, per character, the capsule's translation (read from the Jolt adapter directly, so the read is not journaled),
`respawnIsDue` and movement's `teleportPending`. After the step it reads that tick's `setBodyTransform` entries from the
journal: the first write to the weapon, the first to the guard, and the first and last to the capsule. The bodies and the
attachment offsets come from each brawler's physics declarations. Positions are compared bit for bit.

The flat scenario has one respawn: B (character 2) at tick 355. Its capsule starts that tick at (1.79999995, -41.0257874,
-14.828639); movement's first capsule write is the respawn point `kRespawnB` (1.85, 1.5, -22.415). Weapon and guard are written
at (1.79999995, -40.7257881, -14.828639), the start position plus their offset (0, 0.3, 0).

## 3. The cases

- `SimulatableBrawler.RespawnAttachment.TheRespawnTickAttachesAtThePreTeleportCapsule` requires exactly one respawn in the run,
  at B and tick 355; that the first capsule write is `kRespawnB` and the start is more than 1 m from it (so the two answers
  differ); then checks that the weapon and the guard attach at the start position plus their offsets.
- `SimulatableBrawler.RespawnAttachment.ANormalTickAttachesAtTheCapsule` takes B at tick 180, a tick with no respawn and no
  pending teleport on which the capsule has moved since the previous tick. It checks that the first and last capsule writes
  equal the start position, and that the weapon and the guard attach at start plus offset. It then sweeps every character-tick
  with no respawn and no pending teleport: 1197 of the 1200 (tick 1 of both characters carries the registration teleport, and B's
  tick 355 the respawn). On all of them no capsule write moves the capsule and both attach at the capsule.

Both carry `[SimulatableBrawler][RespawnAttachment]`.

## 4. Seen failing (task A0b)

With the guard block moved after the movement block, the respawn case fails on the guard only: it attaches at
(1.85000002, 1.79999995, -22.4150009), the respawn point plus its offset, instead of the pre-teleport position. The weapon
still attaches before the teleport. The normal-tick case passes, sweep included (1197 ticks, no mismatch): on a normal tick
the order does not show.
