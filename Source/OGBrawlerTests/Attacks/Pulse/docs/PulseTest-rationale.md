<!-- SPDX-License-Identifier: BUSL-1.1 -->
# PulseTest — rationale

Source: `PulseTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task X1 (2026-12-15). Pulse is a temporary test feature (og-brawler's
`PulseSimulation-rationale.md`); task X2 removes it with these cases.

Tags: `[SimulatableBrawler]` puts every case in the `[@og]` whitelist; `[BrawlerPulse]` selects them.

## 1. The cases

- **Integrate** (`PulseIntegrate.*`), over the sub-simulation alone, as the ring-out rig does: a local composite of
  Pulse's `State` and movement's `State`, a derived composite of Pulse's `DerivedState`, and `integrate` called with a
  view and the tick. Held and ready fires (`fired`, `firedTick`, `centre` equal to the movement position, `readyTick`,
  `firedThisTick`), and the next tick's `firedThisTick` is false; not held does not fire; held through the cooldown
  never fires; held on exactly `readyTick` fires again, at the new position.
- **Input** (`PulseInput.*`): the packer, `makeSimPlayerInput`, writes bit 1 for `pulse` and bit 0 for `holdGuard`,
  both, and neither; Pulse's view reads bit 1 only, so hold-guard's bit alone is not a pulse.
- **Report** (`PulseReport.*`), the pre hook called directly over a storage, with each fire posed on the firer's
  `State`: the event's contents (root body id, reaction row, direction, attack id) for a target 1 m away horizontally
  and 5 m above; only the tick after the fire reports; the firer is not reported; a fire with no one in range reports
  nothing, and the same fire reports once the target moves into range.
- **Detection and routing** (`PulseDetection.*`), over `BrawlerComposition<…>::SystemsExec`, the shipped list of
  systems, with stub physics and query adapters (no body moves; no query hits) and `drivesBody` false, so each
  position stays where it is placed. A fires on tick 1; on tick 2 routing gives B (1 m away horizontally, 5 m above)
  Pulse's reaction and B's machine enters `HitFlinch`; C (5 m away) and A are not hit. Three more characters sit on
  the radius boundary: one exactly on it and one a float step inside it are hit, one a float step outside it is not.
- **Wire size** (`PulseWireSize.ThePulseSlicesAndWireSyncSize`), as `ProjectileWireSizeTest.cpp`: 21 B.

## 2. Why the boundary has three targets

The brief asked for one target just below the radius and one just above. With the check written as "squared length
greater than the squared radius is outside", flipping it to "greater or equal" moves only a target exactly on the
radius, which neither of the two reaches. The target exactly on the radius (a horizontal offset of 3 along one axis,
whose square is exactly 9) is the one that tells the two checks apart.

## 3. The self-hit skip

Routing skips an event whose target is its attacker, so the executor case's "A is not hit" holds with or without
Pulse's own skip. `PulseReport.AHitOnTheFirerIsNotReported` reads the report and is the case that fails without it.
