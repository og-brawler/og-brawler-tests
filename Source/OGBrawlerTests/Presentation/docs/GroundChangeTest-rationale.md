<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `GroundChangeTest.cpp` — rationale

Source: `Source/OGBrawlerTests/Presentation/GroundChangeTest.cpp`. The file has no guards document.

It checks the ground sample's last two changes (`GroundSampleSubSimulation-rationale.md` §4) and the record's `groundChange`
and `groundChangeBefore` made from them (`BrawlerPresentationInput-rationale.md` §2). The first case calls the rule with
made-up samples. The others step a scene of its own on Jolt (`goldenTraceScene::Scene`), so they compile only where
og-simulation's Jolt layer is present. One character walks from tick 40 onto a ramp of 20° that is 1 m long, and over its
crest onto a platform. It is lifted off the platform at tick 190 and lands on the ramp, and is lifted off the ramp at 250
and lands on it again. That gives five changes: the toe, the crest, a landing, leaving the ramp, and a landing. Lifting it
off the level platform is not a change. The test reads the change ticks off the run itself, from the normals of neighbouring
ticks.

A rollback case runs a second scene with every input 6 ticks late or early, assigns the first run's `State` of the restored
tick, leaves the derived state as the client had it, and simulates up to the correction's arrival with the true input.

| Case | Pins |
|---|---|
| `GroundChange.TheLastTwoAreKeptAndAResimulatedTickTakesItsOwnBack` | `withChangesSince`: no change on level ground, for 0.05°, or on a face that stays; a change has its tick, and the normal, the height and the contact point before it; the last two are kept; a tick simulated again gives the same pair with the first height and point, and no change when the ground did not change on it after all; a tick before both removes both; a landing from no ground, and a root above the probe's reach or below the old plane, have no height and no point; the reach grows with the slope: at 0°, 20° and 40° a root 1 mm below the highest supported one has a height and one 1 cm above it has none |
| `GroundChange.TheRecordHasTheTickAndTheGroundOfTheTickBefore` | on all 310 ticks: the last two changes are at the ticks where the record's own normal changed, and each has the normal of the record of the tick before, bit for bit, and the height that record's root, point and normal give, within 0.01 mm; after the toe and the crest it has that record's ground point too, and after the landings and the lift it has none |
| `GroundChange.TheHeightBeforeFollowsThePresentedRootAndThePointStays` | a presented root 7 cm above the simulated one makes the height 7 cm larger and leaves the point before where it was |
| `GroundChange.AResimulationFromBeforeTheChangeFindsTheAuthoritysTick` | late inputs, three corrections restored 1 or 4 ticks before the toe, two before the client has reached it and one after: both changes equal the first run's on every resimulated tick, but for the point before, which is only required to lie on the same plane |
| `GroundChange.AResimulationFromAfterAChangeThePredictionMissedDatesItToItsFirstTick` | the known limit: late inputs, restored 2 ticks after the toe: the normal is right, and the change is dated 3 ticks late |
| `GroundChange.AResimulationThatTakesAnEarlyPredictedChangeBackLeavesAPairThatEndsOnTheTrueOne` | the other limit: early inputs, restored 3 ticks before the toe: the last change is the true one, and the one before it is the return to level ground at the first resimulated tick |
| `GroundChange.AnEarlyPredictedChangeKeepsItsTickWhenTheResimulationStartsOnTheTrueOne` | the third limit: early inputs, restored 1 tick before the toe or 2 ticks after it: the normal is right, the change keeps its predicted tick, 6 ticks early, and there is no extra pair |
