<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: CallJournalTest.cpp -- a RETIRED file -- retired by og-brawler-feature-separation G2d: the call journal's test, which pinned the same order until then. It must NOT resolve -->
# SubSimulationOrderTest — rationale

Source: `SubSimulationOrderTest.cpp`. Added by task A23 of the og-brawler-feature-separation initiative (2026-12-10).
This file has no guards document: the test file carries no `⛔` tag.

It pins og-brawler's list of sub-simulations, `simulatableBrawler::SubSimulations` (`SimulatableBrawlerTypes.h`), which
`SimulatableBrawler::integrate` hands to og-simulation's `integrateSubSimulations` (`SubSimulationList.h`), and the two
things derived from or declared beside it: `ExecutionOrder` and the four `IntegratesBefore` declarations.

## 1. The cases

All five carry `[SimulatableBrawler][SubSimulationOrder]`. Every check is on a compile-time constant, but each is a runtime
`CHECK`, not a `STATIC_REQUIRE`: a scratch build that reorders the list (A23's swap measurement) must still build, so the
pin fails as a test, not as a compile error.

- `Character.SubSimulationOrder.TheListIsTodaysRunOrder`: the list is ground sample, machine, guard, projectile, radial,
  ring-out, movement: the ground sample first, where its pre-step ran until task P3, then the order the six blocks of
  `SimulatableBrawler::integrate` ran in before A22, and the order the call journal (`CallJournalTest.cpp`) pinned until
  og-brawler-feature-separation task G2d deleted it.
- `Character.SubSimulationOrder.ExecutionOrderIsTheListsDependencies`: `ExecutionOrder` is og-simulation's
  `SubSimulationDependencies_t` of the list, which is the tuple of the seven `Dependencies` in the list's order, and
  og-simulation's list-level check, `findFirstListViolation`, finds no violation in the list, told the brawler's derived
  composite (`simulatableBrawler::DerivedState`). It asks the question og-simulation's loop asks; until task P1 the case
  called the raw `findFirstViolation` on `ExecutionOrder`, which carries no `IntegratesBefore`. Until A23
  `ExecutionOrder` was a hand-written tuple that listed the radial before the projectile, the reverse of the order that
  ran.
- `Character.SubSimulationOrder.TheThreeCapsuleReadersIntegrateBeforeMovement`: the machine, the guard and the radial
  each declare `IntegratesBefore = SubSimulationList<brawlerMovementSimulation::SubSimulation>`, and the projectile,
  ring-out and movement declare none. Since P3 the case also checks the ground sample's, the same list: it reads
  movement's `State` as the tick finds it, a read og-simulation accepts only with that declaration. og-simulation's `declaredOrderHolds` holds for the shipped list and fails for three
  scratch lists: movement before the guard, before the radial, and before the machine.
- `Character.SubSimulationOrder.TheCapsuleReadersDeclareNoMovementStateRead` (task P1): the machine's, the guard's and
  the radial's `Dependencies::External` hold neither `brawlerMovementSimulation::State&` nor
  `const brawlerMovementSimulation::State&`. All three declare `IntegratesBefore` movement, so og-simulation's
  list-level check accepts a `const` read of movement's `State` from any of them as a read before the owner integrates:
  the value at the start of the tick. Such a read would compile without a word; this case makes adding one a reviewed
  change (its test fails).
- `Character.SubSimulationOrder.TheRenderSnapshotCountsTheListsBodies`: `brawlerComposition::BodiesPerSlotOf`
  (`BrawlerComposition.h`), applied to the brawler's pack, is 6, the literal it replaced in A23, and equals the number
  of distinct physics declarations the seven sub-simulations list (guard 1, projectile 3, radial 1, movement 1; the
  ground sample's one entry is movement's declaration, counted once). Until P3 the case summed the lists' sizes; with the
  ground sample listing movement's declaration, a sum would count the capsule twice.

## 2. Seen failing (task A23)

With the projectile and the radial swapped in the list (the swap measurement), the first two cases fail and the other
two pass. A list with the guard or the radial after movement, or with ring-out after movement, does not build: og-simulation's
loop refuses the first two with `SUB-SIMULATION ORDER` and the third with `EXECUTION ORDER VIOLATION`. With the guard
(or the radial) moved after movement and its `IntegratesBefore` deleted, the list builds and the first three cases fail.
The third reads each declaration through a trait, not by naming the member, so that scratch still builds.

## 3. Seen failing (task P1)

With `const brawlerMovementSimulation::State&` added to the machine's `Dependencies::External` (a forward declaration
of that `State` in `DAttackMachineTypes.h`, and movement's `State` added to the three test rigs that build the machine's
dependencies against a composite of their own), the tree builds: og-simulation's list-level check accepts the read,
because the machine declares `IntegratesBefore` movement. `TheCapsuleReadersDeclareNoMovementStateRead` then fails at
its machine check (`!true`), and it is the only failing case of `[@og]`. Without the rig edits the poisoned tree does
not build: a rig composite without movement's `State` cannot resolve the read.

## 4. Seen failing (task P3)

With a fourth projectile declaration added to the projectile's `PhysicsDeclarations` (a seventh distinct declaration),
the tree builds and `TheRenderSnapshotCountsTheListsBodies` fails (`6 == 7`). With the ground sample listed after the
machine, the tree does not build: the machine reads the `GroundSample` slice the ground sample writes, and og-simulation
refuses the list with `EXECUTION ORDER VIOLATION`, naming `brawlerGround::GroundSample`. With the ground sample's
`IntegratesBefore` deleted, the build is refused the same way, naming `brawlerMovementSimulation::State`.
