<!-- SPDX-License-Identifier: BUSL-1.1 -->
# PulseTest — rationale

Source: `PulseTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task X1 (2026-12-15). Pulse is a temporary test feature (og-brawler's
`PulseSimulation-rationale.md`); task X2 removes it with these cases. Task X1b (2026-12-18) gave Pulse a body and a
real overlap query and rewrote the report and detection cases for it.

Tags: `[SimulatableBrawler]` puts every case in the `[@og]` whitelist; `[BrawlerPulse]` selects them.

## 1. The cases

- **Integrate** (`PulseIntegrate.*`), over the sub-simulation alone, as the ring-out rig does: a local composite of
  Pulse's `State` and movement's `State`, a derived composite of Pulse's `DerivedState`, and `integrate` called with a
  view, the tick, a stub physics adapter and default bindings. Held and ready fires (`fired`, `firedTick`, `centre`
  equal to the movement position, `readyTick`, `firedThisTick`), and the next tick's `firedThisTick` is false; not held
  does not fire; held through the cooldown never fires; held on exactly `readyTick` fires again, at the new position.
- **Input** (`PulseInput.*`): the packer, `makeSimPlayerInput`, writes bit 1 for `pulse` and bit 0 for `holdGuard`,
  both, and neither; Pulse's view reads bit 1 only, so hold-guard's bit alone is not a pulse.
- **Report** (`PulseReport.*`), the pre hook called directly over a storage, with each fire posed on the firer's
  `State` and the query's hits scripted through a stub adapter: the event's contents (root body id, reaction row,
  direction to the hit's object position, attack id) and the query placed at the centre; only the tick after the fire
  reports; a hit on the firer is not reported; two hits on one root give one event, and the events are in ascending
  root body id whatever order the query returns.
- **Body** (`PulseBody.*`): the declaration's body (a 0.25 m sphere in `pulse` that blocks nothing, gravity off), its
  one query volume (a sphere of the radius searching `body`) and the zero offset; and, over a Jolt scene, after every
  tick the emitter body and `State::bodyState` are at the capsule, including after a teleport.
- **Detection and routing** (`PulseDetection.*`), over a Jolt scene (`goldenTraceScene::Scene`, the shipped
  `BrawlerComposition<…>::SystemsExec` over Jolt's adapters) with gravity scaled to 0 and no statics, so each character
  stays where it is spawned. A fires on tick 3; on tick 4 routing gives B (2 m away) Pulse's reaction, with the
  direction from the centre, and B's machine enters `HitFlinch`; a character 2.9 m away is hit; one 5 m away, one 3.7 m
  away and one 4 m straight above A are not, and neither is A. The last case moves A's capsule and emitter 20 m away
  between the fire and the query: B is still hit, so the query is placed at the centre, not at the emitter.
- **Wire size** (`PulseWireSize.ThePulseSlicesAndWireSyncSize`), as `ProjectileWireSizeTest.cpp`: 21 B, the off-wire
  body included.

## 2. Reach

The query finds a target when the 3 m sphere overlaps its `body` shape (the radial's 0.3 m sphere 0.3 m above the
capsule), so the edge of reach is about 3.3 m between the centre and that shape, not 3 m to the capsule. The cases keep
clear of that edge (2.9 m and 3.7 m) rather than pin it: X1's three boundary targets tested a squared-distance
comparison that X1b deleted. The target straight above is the one X1's horizontal test would have hit.

## 3. The self-hit skip

The Jolt query adapter leaves out the root body a volume was registered with, and routing skips an event whose target
is its attacker, so the Jolt cases' "A is not hit" holds with or without Pulse's own skip.
`PulseReport.AHitOnTheFirerIsNotReported` scripts a hit on the firer and is the case that fails without it.
