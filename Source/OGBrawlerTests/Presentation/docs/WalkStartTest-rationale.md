<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `WalkStartTest.cpp` — rationale

Source: `Source/OGBrawlerTests/Presentation/WalkStartTest.cpp`. The file has no guards document.

It checks the movement derived state's `walkStart` (`BrawlerMovementSimulation-rationale.md` §12) and the record's `walk`
made from it (`BrawlerPresentationInput-rationale.md` §2). Four cases step a scene of its own on Jolt
(`goldenTraceScene::Scene`), so they compile only where og-simulation's Jolt layer is present. Character A walks from tick
40 to 59 and again from 80, turns its aim at 90, teleports at 110 and attacks at 130; character B pushes into a wall from
tick 40 on.

| Case | Pins |
|---|---|
| `WalkStart.IsKeptWhileTheWalkGoesOnAndNeverComesFromALaterTick` | `walkStartAfter`: the first walking tick makes the start; a later walking tick keeps it; a tick without walking clears it; a start from the same or a later tick is replaced, which is what a resimulation meets |
| `WalkStart.CountsFromTheTickAfterTheCapsuleFirstMovedAndEndsWithTheMovement` | the capsule first moves on tick 40; the record has a walk on exactly the later ticks on which the capsule moves, and its count is the tick minus 40; its start move and aim are the push and the aim |
| `WalkStart.KeepsItsDirectionsThroughATurnAndRestartsAfterATeleportAndAnAttack` | the turn at 90 changes neither the count nor the start aim; there is no walk on the teleport's tick, and the next one counts from it with the new aim; there is no walk during the attack, and the walk after it starts at 1 |
| `WalkStart.ACharacterPushingIntoAWallNeverGetsPastItsFirstWalkingTick` | over the last 61 ticks against the wall the commanded velocity stays above 5 cm/s, at least 40 ticks have no walk, and a tick that has one has a count of 1 |
| `WalkStart.AResimulationCountsTheWalkFromTheAuthoritysStart` | a client whose predictions use A's input 6 ticks late is corrected three times: the authority's `State` is assigned, the derived state is left as the client had it, and the ticks up to the correction's arrival are resimulated with the true input. Restored 40, arriving 50: the first resimulated tick is the walk's first, and the client holds a start from a later tick. Restored 57, arriving 64: it still holds the true start, and predicted the walk's end too late. Restored 80, arriving 92: the same for the second walk. Each time the prediction puts A in a wrong place first. On every resimulated tick, and on every other tick up to 109, `walk` has the authority's count, start move and start aim, and the count is the tick minus 40, or minus 80 in the second walk |
