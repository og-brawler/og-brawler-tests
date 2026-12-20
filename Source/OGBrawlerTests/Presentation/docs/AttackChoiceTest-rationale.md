<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `AttackChoiceTest.cpp` — rationale

Source: `Source/OGBrawlerTests/Presentation/AttackChoiceTest.cpp`. The file has no guards document.

It tests each rule of og-brawler's `swingSequenceFor` (`AttackChoice-rationale.md`) at its boundary, in the authored
ground plane, and then its equality with the simulation's classifier, `dAttackDirection::classify`.

Directions are built from a yaw in degrees as `(sin, cos)` (a yaw of +90 is +X), in double precision and then rounded,
so a move at "aim + 29.9" is 29.9 degrees off the aim to within float rounding, far from the 30-degree edge. The exact
edges are the last case's.

| Case | Pins |
|---|---|
| `AttackChoice.StandingStillGivesTheForwardSwing` | a zero move and a move one float below the standing-still length (0.00001) give 4; a move of exactly that length (the classifier's strict `<`) and twice it give a side (−X: 1, +X: 0) |
| `AttackChoice.UnderThirtyDegreesFromTheAimIsTheForwardSwing` | for four aims, 0 and ±29.9 degrees off the aim give 4; ±30.1 do not |
| `AttackChoice.WithinTenDegreesOfDeadBehindIsTheForwardSwing` | 180 and ±170.1 degrees give 4; ±169.9 do not |
| `AttackChoice.AMoveToTheAimsRightGivesTheLeftSwing` | aim +Y, move −X gives 1 and +X gives 0; for five aims, a move 31, 90 or 169 degrees to the right (a negative yaw offset) gives 1 and to the left gives 0 |
| `AttackChoice.TheAimsAndTheMovesLengthsAreIgnoredAboveStandingStill` | scaling the aim (3.7, 0.01) or the move (0.25) changes no result |
| `AttackChoice.EqualsTheSimulationsClassifier` | the port's three thresholds, three ids and `simTrigPort::kHalfPi` equal the classifier's and og-simulation's (`STATIC_REQUIRE`); `swingSequenceFor` equals `dAttackDirection::classify` on 23 256 samples (72 aims × 72 moves at lengths 3.7 and 0.37, the same pairs with a move one float below, at and above the standing-still length, and moves 0, ±0.001, ±0.00001 and ±0.000001 degrees either side of the ±30, ±170 and 180 degree edges), with all three swings among the answers; `simTrigPort::acos` equals `simTrig::acos` bit for bit on 48 001 values (`SimTrigAcos-rationale.md` §2) |

A plane vector (x, y) is passed to the classifier as the simulation vector (−x, 0, −y), the authored-plane map of
`Presentation/BrawlerModel.h`; the stick argument is the plane vector itself, whose length is all the classifier reads
from it.
