<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `GroundFactsTest.cpp` — rationale

Source: `Source/OGBrawlerTests/Presentation/GroundFactsTest.cpp`. The file has no guards document.

It checks the record's `swingFrame`, `groundNormal` and `groundPoint` (`BrawlerPresentationInput-rationale.md` §2) on real
runs of the simulation. All cases step a scene of its own on Jolt (`goldenTraceScene::Scene`), so they compile only where
og-simulation's Jolt layer is present. The ground is one large slab through the origin, turned by the scenario's slope;
uphill is `simFrame::kForward`. Two characters stand on it:

* **A** stands still. It swings at tick 60 with a diagonal aim, which turns 5 ticks later while the swing runs, swings
  again at 130 aiming straight back, and throws at 200.
* **B** walks uphill from tick 40, across the slope from 100 and downhill from 160, stops at 220, and is teleported 5 m up
  at 230, so it falls to the end.

The record is built through the runtime overload of `presentationInputOf`, from a fake runtime that hands out the scene's
state as the display state and the tick's scripted input as the relayed one. That is the overload the hosts call, so the
way the derived state reaches the record is tested too.

| Case | Pins |
|---|---|
| `GroundFacts.OnFlatGroundTheRecordAndThePoseAreWhatTheyWere` | on level ground, on all 250 ticks for both characters: every field the record had before `swingFrame` and the two ground fields were added, and the whole pose frame made from it, have the bits they had then. The five hashes, one per 50 ticks, were recorded with the code from before that change |
| `GroundFacts.OnFlatGroundTheNormalIsUpAndTheSwingFrameOnlyTurns` | on level ground the normal has `simFrame::kUp`'s bits on every tick; the swing frame is exactly the identity outside swings, and in a swing keeps up and turns forward onto the aim at the press. With every swing aimed at `simFrame::kForward` it is exactly the identity on every tick |
| `GroundFacts.OnASlopeTheNormalAndTheSwingFrameAreTheSimulations` | on a 20° slope: the normal has the bits of the simulation's ground sample on every tick and is the slope's; in both swings the swing frame turns the three axes as the rotation of the radial's initial conditions does (within 1e-6), its up is the slope's normal, and it keeps its bits to the swing's end although the aim turns; the two swings' frames point in different directions |
| `GroundFacts.TheGroundPointAndTheNormalGiveTheFloorUnderTheRoot` | on slopes of 0°, 10°, 20° and 30°, from tick 40 to 229: the point is the simulation's probe point and at most 0.01 cm off the slope; the ground that the point and the normal give straight below the root is where the capsule's shape says it is, 1.06 m + 0.41 m × (1 / cos θ − 1), within 0.5 cm standing and 2 cm walking. `kRootAboveLevelGround` is the static data's ride height plus the capsule's half height. It prints the measured distances |
| `GroundFacts.WithNoGroundInReachThePointIsBelowTheRootAndTheNormalIsUp` | while B falls: the simulation has no probe point, the normal is up, and the point is exactly `kRootAboveLevelGround` below the root |
