<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `PresentationInputTest.cpp` — rationale

Source: `Source/OGBrawlerTests/Presentation/PresentationInputTest.cpp`. The file has no guards document.

It checks og-brawler's `presentationInputOf` (`BrawlerPresentationInput-rationale.md`, `BrawlerPresentation-rationale.md`
§7) on real runs of the simulation, tick by tick. Two fixtures drive it:

* **The radial golden scene** (`Attacks/Radial/GoldenTraceRadialScenario.h`), stepped with `goldenTraceScene::Scene` on
  Jolt: character A swings at B (a blocked right swing at tick 40, a blocked left at 90, a forward swing at 140 that
  hits B, a chain at 260 and 280, a dual tap at 340 and 341); B guards from 35 to 134. The record is built from each
  character's state after each step, with the tick and the scene's step as the clock. The cases that use it compile only
  where og-simulation's Jolt layer is present (`__has_include`, like the golden-trace tests).
* **A replay** with og-brawler-tests' mock physics (`BrawlerSimulationMocks.h`), one character pressing a right swing
  at tick 3, a throw at 50 and a left swing at 100, with a correction over the correction wire
  (`correctionStateBuffer::write` and `readInto`).
* **The slope golden scene** (`goldenTraceSlopeScenario::Scenario`, from `Attacks/Interaction/InteractionGoldenTraceSlopeScenario.h`),
  stepped the same way on Jolt: seven characters swing and shoot at each other on a slope. It is the fixture with real
  knockbacks. Measured before the case was written: 14 hits over the scene, 12 with the Knockback reaction (the first
  at tick 120, on characters 2 and 7) and 2 with Stun (tick 1080 on character 1, tick 1369 on character 4).

The expected tick counts were measured on the scene before they were written down (§3 of
`BrawlerPresentationInput-rationale.md` states them).

| Case | Pins |
|---|---|
| `PresentationInput.ASwingCountsItsTicksFromItsStart` | for A, ticks 138 to 174: the clock is the tick and the scene's step, the flags Supported; the forward swing starting at 140 is Attacking with sequence 4, `ticksInState` = tick − 140 and `swingTicks` = tick − 139 up to 171, `swingTicks` 0 on its last tick (172), Idle with no sequence before and after |
| `PresentationInput.ADualTapRestartsTheSwingTimerButNotTheStateTime` | the opening at 340 (sequence 0, `swingTicks` 1, `ticksInState` 0); at 341 sequence 4 with `swingTicks` still 1 and `ticksInState` 1; then both count from 340 to 372, `swingTicks` 0 at 373, Idle at 374; over ticks 1 to 374 exactly one tick has `swingTicks` not advancing while `ticksInState` does |
| `PresentationInput.AChainFollowUpRestartsTheSwingTimer` | around the follow-up of the chain opened at 260: `swingTicks` 42 at 301, 0 at 302, then the follow-up (sequence 2) at 1 from 303, while `ticksInState` keeps counting from 260 |
| `PresentationInput.AHitShowsOnTheHitterAndOnTheCharacterHit` | A's hit-target count is 1 from the landing tick (158) to the swing's end and 0 otherwise; B is HitFlinch from 158 to 201 with the Stun reaction, `ticksInState` = tick − 158 and the Frozen flag, Idle and only Supported before and after |
| `PresentationInput.ThePoseFrameKeepsItsFieldsOnEveryTick` | on all 400 ticks for both characters, `poseFrameOf` of the record has the sim id, tint, flags (support and frozen from the movement flags), guard up, machine state and active sequence read straight from the state, the root the caller passed (the movement body's position here) and the facing `facingRotationOf(horizontalFacingOf(remoteFacingOf(GuardBody, guard)))`, as the pose frame had them before the record; swing ticks and turned facings occur |
| `PresentationInput.TheSimFacingIsTheGuardBodysFacingOnEveryTick` | on all 400 ticks for both characters, `simFacingWorld` equals, bit for bit, the guard body's flattened forward in the authored ground plane (`authoredPlanarOf(remoteFacingOf(GuardBody, guard))`); `simFacing` turns the simulation's forward onto the same direction, within 1e-5; at tick 1 A faces (−1, 0) and B (1, 0); facings other than plain forward (0, 1) and facings off the ±X axis both occur |
| `PresentationInput.AKnockbackAndAStunShowTheSimulationsReaction` | on the slope scene, for every character on every tick its hit routing reports a hit (`InboundHit::wasHitThisTick`): the record is HitFlinch with `ticksInState` 0 and `hitReaction` equal to the hit's `reactionKind`; on every later HitFlinch tick it keeps that reaction; both Knockback and Stun hits occur |
| `PresentationInput.ARollbackResimulationRebuildsTheFirstPassRecord` | the client's records equal the authority's on the shared ticks 1 to 12; after a misprediction at 12 they differ on each of ticks 13 to 20; after adopting the authority's tick-12 state over the wire and resimulating, every field read from the state equals the authority's first pass in every record from 13 to 140, over swing and throw ticks. The case passes a zero root and no input, walk, predicted attack, ground or move edge, so `root`, `facing`, `intent`, `newestInputActions`, `walk`, `predictedAttack`, `groundNormal`, `groundPoint` and `moveEdge` are the same on both sides and are not checked here. The mock physics never moves the capsule, so its character never walks; `WalkStartTest.cpp` takes `walk` through a correction |
| `PresentationInput.TheRuntimeOverloadReadsTheDisplayClockAndOnlyTheLiveIntent` | through a fake runtime: the clock comes from the display snapshot, the ticks from it (0.5 s = 30 ticks), velocity (2 units/s along +X) is (−200, 0) cm/s in the ground plane, the ring-out flag and respawn tick are set and the pose frame drops the ring-out bit; the intent is filled only for live input that has the visualization input (aim +X → (−1, 0), move 0.5 forward → (0, 0.5)); no id, an unknown id or no snapshot answer `std::nullopt`; with an input relayed for the character and no live input, the facing, the intent and the actions are the relayed input's, applying at 80 + 6 = 86; with live input, the record is bit-equal whether an input was relayed or not, and its actions are the live buttons, applying at 77 + 1 + 2 = 80; a live move without any capture behind it is no move edge; a walk that started on tick 70 counts 8 on display tick 77, with or without live input; the predicted attack is the live press's, on tick 80, and for a relayed throw the throw on 82; a relayed input that applies at 86, further ahead than its delay allows, predicts nothing |
| `PresentationInput.ARemoteCharacterIsPresentedFromItsRelayedInput` | over five relayed aims and both facing rules: the facing is, bit for bit, the facing of the relayed aim, the intent is the relayed aim and move in the ground plane, and the local flag is clear |
| `PresentationInput.ARemoteCharacterWithNothingRelayedKeepsTheFacingRule` | over five guard facings and both facing rules: the facing is, bit for bit, the facing rule's; no intent, no actions, no local flag; with the default rule the facing is the identity |
