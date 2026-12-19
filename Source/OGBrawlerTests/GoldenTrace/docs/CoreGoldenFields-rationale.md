<!-- SPDX-License-Identifier: BUSL-1.1 -->
# CoreGoldenFields — rationale

Source: `CoreGoldenFields.h`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A25a (2026-12-10), the recorder split by owner (design §8 item 6).

## 1. What it records

`goldenTraceCore::CoreGoldenFields` is the core's field owner (`GoldenTraceScene-rationale.md` §6): the fields that stay
when either attack feature is removed. For each character, each field name starting with the character's prefix:

- the guard's and movement's bodies, from their sub-simulations' `PhysicsDeclarations`: `body.GuardAxis.*` and
  `body.CharacterCapsule.*` (position, rotation, linear and angular velocity);
- `movement.velocity`, `movement.committedStepDir`, `movement.flags`;
- `machine.currentState`, `machine.activeAttackSequence`;
- `ringout.flags`, `ringout.respawnAtTick`, and the score system's `ringout.score`;
- the inbound hit: `hit.inboundHit`, `hit.inboundGuardBlocked`, `hit.inboundDirection`.

That is 19 fields per character. Every field except the bodies keeps the unsplit owner's name, tag and read
(the unsplit trace's, stored by task A0c; its recorder was retired by task A25b); task A25b's union check pinned it
until og-brawler-feature-separation task G2d deleted the check with the unsplit traces.

The inbound hit belongs to the core: it is the character's own record of being struck, written by hit routing for
either attack. The machine is the core's attack machine; its fields hold the active sequence, not the feature that
started it.
