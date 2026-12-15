<!-- SPDX-License-Identifier: BUSL-1.1 -->
# SubSimulationIntegrateTest — rationale

Source: `SubSimulationIntegrateTest.cpp`. Added by task A22 of the og-brawler-feature-separation initiative (2026-12-10).
It pins the eight `SubSimulation`s of og-brawler and the brawler's tick context (`TickContext.h`, and its rationale in
og-brawler's `TickContext-rationale.md`): one tick through og-simulation's `integrateSubSimulation` equals the call each
sub-simulation's block in `SimulatableBrawler::integrate` made before A22. For the ground sample (task P3) it is the
ground pre-step's call that `SimulatableBrawler::integrate` made before P3, `brawlerMovement::attackGroundOf`.

## 1. The equivalence cases

Each case builds two lanes from the same start: its own `simulatableBrawler::State` and `DerivedState`, a mock physics
adapter and a mock query adapter (`BrawlerSimulationMocks.h`), each wrapped in the call journal's adapters
(`JournalingAdapter.h`), with the capsule, the weapon and the guard placed off the origin. Both lanes share one default
`simulatableBrawler::StaticData`, one set of bindings (each body a distinct id; the guard has a shape, the capsule two
query volumes), the input, the character bindings, the ground sample and `rooted`. Since P3 the sample is a slice of
`DerivedState`: before the tick each lane writes the shared sample into its own `DerivedState`, where the machine and the
guard read it. Since P4b the machine and movement also read the inbound-hit slice of each lane's `DerivedState` through
their dependencies.

* **The context lane** builds a `brawlerCharacter::TickContext` over its objects and runs
  `integrateSubSimulation<X::SubSimulation>`.
* **The direct lane** makes the old block's call: the same utils, `makeDependencies` from the lane's two composites,
  the view from `PlayerInputView::from(input)`, and the narrow `integrate` (the machine's `integrate3`) with the
  block's arguments in the block's order, less the slices the narrow call reads from its dependencies (the ground
  sample since P3, the inbound-hit slice since P4b).

`requireSameTick` then checks three things:

* **the journal**, entry by entry, as `callJournal::Journal::describe` prints it: the tick, the operation, the body and
  every argument word, bit for bit;
* **the State**, as its wire bytes (`writeCompositeToSyncedBuffer`, as `CompositeByteOracleTest.cpp` reads it);
* **the DerivedState**, field by field, over its nine slices. A `static_assert` names the nine, so a slice added to
  the composite fails the build here until the comparison reads it.

Eight cases, each with a check that the tick did the work the comparison needs:

| case | start | what shows the tick did something |
|---|---|---|
| `MachineFromIdleEqualsTheDirectCall` | Idle, a left press | the machine is `Attacking` |
| `MachineHadoukenEqualsTheDirectCall` | Idle, the held Hadouken press of `StartPrecedenceTest.cpp` | the active sequence is the Hadouken sentinel, a spawn is requested, and the capsule was read |
| `GuardEqualsTheDirectCall` | a tilted ground sample | the journal has the guard body's calls and none on the weapon |
| `ProjectileEqualsTheDirectCall` | all three pool slots alive | the journal has calls on each of the three projectile bodies |
| `RadialEqualsTheDirectCall` | a swing started by a direct machine call in both lanes | the journal has the weapon's calls |
| `RingoutEqualsTheDirectCall` | the capsule below the kill plane | the death edge is set and the respawn tick is `tick + respawnDelayTicks` |
| `MovementEqualsTheDirectCall` | a forward stick | the journal has the capsule's calls |
| `GroundEqualsTheDirectCall` (P3) | each lane's query scripted to report a tilted floor | the query was swept, and the sample is not world up |

The radial's case starts the swing with the direct machine call in both lanes, so the machine's calls are in both
journals before the radial's.

## 2. The `rooted` pin

`TheContextRootedIsRootsCharacterOnAHoldGuardTick` is the seam-level pin that task A19's review (N3) asked for: until
A22 a product-site fault in `rooted` was caught only by the goldens and the byte oracle, because movement's own suite
drives `integrate` through its rig.

* Three `SimulatableBrawler`s start equal. The input holds the guard (`kInputFlagHoldGuard`) with the stick forward,
  so `rootsCharacter(input)` is true.
* The first runs the product's `SimulatableBrawler::integrate`.
* The second runs the eight `integrateSubSimulation` calls (Pulse's last, since X1), the ground sample's first, through a context whose `rooted`
  is `rootsCharacter(input)`; the third does the same with `rooted` false. Until P3 they ran the ground pre-step and six
  calls.
* The second and third differ in their State bytes (movement writes its frozen flag), so the pin can fail.
* The product equals the second: the same journal, State and DerivedState.

A product site that hands the context `false` makes the product equal the third and fail the comparison.

## 3. Tags

The cases carry `[SimulatableBrawler]`, which the module's `[@og]` alias lists, and `[SubSimulationIntegrate]`.
