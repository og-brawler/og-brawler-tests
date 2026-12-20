<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `PresentedDirectionsTest.cpp` — rationale

Source: `Source/OGBrawlerTests/Presentation/PresentedDirectionsTest.cpp`. The file has no guards document.

It tests og-brawler's `presentedDirectionsOf` (`PresentedDirections-rationale.md`) rule by rule, with a walk speed of
300 cm/s and a simulation facing of 37 degrees and velocity (−120, 45) cm/s that no input case produces by accident.

**The yaw convention is checked against an independent rotation, not restated.** `worldOfBody` turns a body vector
into the world with a quaternion about −Z by the facing (`glm::angleAxis`), not with `bodyOf`'s formula, so the facing
and `moveBody` are checked by turning them back into the world.

| Case | Pins |
|---|---|
| `PresentedDirections.WhenTheInputMayNotDriveTheIntentChangesNothing` | with `inputMayDrive` false, two intents give results bit-equal to the result without one: the simulation's facing, `fromInput` false; with no intent the flag changes nothing either |
| `PresentedDirections.TheIntentSetsTheFacingTheMoveAndThePreview` | an aim along +X and a move along −Y give a facing of 90, a `moveBody` of (300, 0) (the character's left) and the right swing as the preview; a zero move with an aim along −Y gives a facing of 180, a zero move and the forward swing; a short move (0.1) gives 0.1 × 300 forward |
| `PresentedDirections.AnAimOfZeroKeepsTheSimsFacing` | an aim of (0, 0) or (−0, −0) keeps the facing at 37 bit for bit, still walks the move, and previews against the facing (the left swing for a move along +Y); an aim of (1e-20, 0) is an aim (90 degrees) |
| `PresentedDirections.TheMoveIsClampedToWalkSpeedAndTurnedIntoTheFacing` | for 16 aim and move pairs, a move of length 2.5 gives a `moveBody` of length 300 which, turned back by the facing, is the move's direction × 300; the simulation's velocity, turned into its facing and back, is unchanged |
| `PresentedDirections.APositiveYawTurnsForwardTowardPlusX` | an aim along +Y is 0 (exactly), +X is +90, −X is −90, −Y is 180; for six aims, the presented facing turns the body's forward onto the aim, and `directionOfYaw` gives the aim's direction back |
| `PresentedDirections.ThePreviewIsTheSwingAPressWouldStartNow` | from the input, a move to the aim's right previews the left swing, to its left the right swing, none or straight behind the forward swing, also for a short move; from the simulation (no intent), the facing and the velocity give the same mapping at facings 0 and 90 |
| `PresentedDirections.TheRecordOverloadReadsTheRecordsFacingVelocityAndIntent` | the `PresentationInput` overload equals the loose overload given `yawDegOf(simFacingWorld)`, `planarVelocityWorld` and `intent`, with and without an intent, and passes `inputMayDrive` through |
