<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: MachineDifferentialTest-rationale.md -- a RETIRED doc -- retired by og-brawler-feature-separation G2d: the machine differential's doc, deleted with its test; §1 records what it covered until then. It must NOT resolve -->
# StartPrecedenceTest — rationale

Source: `StartPrecedenceTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag. It pins two
interactions between the attack machine's core and its two features, which og-brawler-feature-separation task A14 wrote
as named calls (`DAttackMachineSimulation-rationale.md` §18). Both cases were written for A14 and seen green on the code
before it (A13's tree) and after it.

## 1. Why these two

Until og-brawler-feature-separation task G2d the machine differential (`MachineDifferentialTest-rationale.md`) compared
the whole machine against a frozen copy of it, so it saw every change in behaviour that its random drivers reached, and
these two cases named the two interactions A14 had to place by hand, so that a failure said which one broke. Since G2d
they are those two interactions' only pins:
* **The start precedence** (`DAttackMachineSimulation-guards.md` G-11). In `Idle` the projectile is asked before the radial.
* **The guard-block fall-through.** The `Attacking` case's guard-block recoil has no `break`: the rest of the case runs on the
  same tick, so the exit to `Idle` can run after it. The closed-loop differential injected guard blocks only while the
  radial was in a damaging segment, where the radial is busy and the exit cannot run, so it did not reach this; the open
  loop did, by chance.

## 2. The rig

One character on a mock physics adapter (`brawlerTestMocks::MockPhysicsAdapter`) with a composite of exactly what
`integrate3`'s `Dependencies` name: the radial's `InitialConditions` and `State`, the machine's `State` and the projectile's
`InitialConditions`, plus the projectile's `State`, which `integrate3` does not read. Each step calls
`dAttackMachineSimulation::integrate3` directly at 60 Hz (tick 100), with a derived composite of a default ground
sample and the rig's `inbound` slice (both read through the machine's `ExternalDerived`, since P3 and P4b), and with the machine's own log lines captured
through `::ogblog::setGlobal` (restored when the rig goes away).

## 3. The cases

| case | the setup | what it checks |
|---|---|---|
| `DAttack.StartPrecedence.HeldProjectilePressAtIdleLaunchesAndDoesNotSwing` | `Idle`; attack 2 held with the stick dead back (the held projectile trigger). `REQUIRE`s that the trigger is true, that a button is held, and that `dAttackDirection::classify` would give a real swing: the press is a start for both features | one step: `Attacking` with `kHadoukenSequenceSentinel` active (not the swing), a spawn request, the radial's initial conditions equal to the machine's active id, the Hadouken's `Idle -> Attacking` line and no swing line |
| `DAttack.StartPrecedence.GuardBlockWhileTheRadialIsIdleFallsThroughToIdle` | `Attacking` with swing 0 active for 0.5 s, the radial idle (`currenSequenceId` set to `InvalidAttackSequenceId`: its default is 0), nothing queued; a guard block arrives and no button is held | one step: the `GuardFlinch` line and then the `Attacking -> Idle` line on the same tick, and the machine `Idle` with time 0, nothing active or queued, the radial's initial conditions cleared |

The second case ends in `Idle`, not `GuardFlinch`: the recoil's state is overwritten by the exit on the same tick. That is
today's behaviour, recorded here as found; this case pins it so that a moved exit or an added `break` is seen.

## 4. Seen failing

On A14's tree, each case was failed by a poison build of the product (each restored byte-identical):
* the radial's `wantsStart` asked first, with a `break` after it: the first case failed (and 19 others);
* a `break` after the guard-block recoil: the second case failed, with the open-loop differential (first at tick 2); the
  closed loop passed, as §1 says;
* the radial's `onOtherStarted` writing `InvalidAttackSequenceId` instead of its marker: the first case failed on the radial's
  initial conditions.
