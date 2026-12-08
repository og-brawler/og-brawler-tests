<!-- SPDX-License-Identifier: BUSL-1.1 -->
# MachineDifferentialTest — rationale

Source: `MachineDifferentialTest.cpp`, with its reference machine `LegacyMachineOracle.h`. This file has no guards document:
nothing in it needs a `⛔` tag. It is the closed-loop machine oracle of the og-brawler-feature-separation initiative (task A0a;
design rev 3, §8 item 4). The oracle is transitional: task G2 deletes it, and `LegacyMachineOracle.h` with it, after the gate.

## 1. What it proves

The separation moves the attack machine's code around without changing what it does. The differential holds the production
machine against a frozen copy of the machine as it was when the initiative started, and fails on the first tick where any
attack-owned byte differs.

- **The reference.** `LegacyMachineOracle.h` is `DAttackMachineSimulation.h` at og-brawler `92e6f54`, copied into namespace
  `legacyMachine`. Its tags and docs pointer are stripped, because `guard_tag_lint` reads tags in every source file and the copy
  must not register a second site for each guard. The other differences are the minimum the copy needs to compile in the test
  tree: its includes are spelled `OGBrawler/...` (only the og-brawler root is on the test target's include path), the forward
  declaration of `DAttackRadialSequence` stays outside the namespace (inside it would declare a second, incomplete class), and
  the `SerializableFields` specialization stays at global scope (an explicit specialization must be declared in its template's
  namespace) and names `legacyMachine::dAttackMachineSimulation::State`.
- **The two machines are distinct types.** Two `static_assert`s at the top of the test pin that the legacy State is not the
  production State but has the same `syncSize`, and that the copied constants equal the production ones. A later task that
  changes a copied constant or the State's `syncSize` fails to compile here. The assertion does not pin the layout: a change
  that keeps the size, such as two entries swapped in the production State's `SerializableFields` list, still compiles. The runs
  catch a layout change. The differential compares the two States field by field, by name (`compareLanes`), so a production
  field that is renamed or removed no longer compiles there, and one whose value changes diverges. A reordered wire layout keeps
  every name and value, so it passes the differential; it changes the wire bytes, and the byte oracle
  (`CompositeByteOracleTest.cpp`), which hashes those bytes every tick, fails on the first tick where the moved fields' bytes
  differ.

## 2. The closed loop

`DAttack.MachineDifferential.ClosedLoopMatchesTheLegacyMachine` runs two characters. Each character has two lanes, one per
machine. A lane is a test composite of the radial IC and State, the machine State, and the projectile IC and State, with its
own derived states and bindings. Each lane runs its machine, then the real projectile `integrate`, then the real radial
`integrate`, the order `SimulatableBrawler` uses. The legacy lanes share one `MockPhysicsAdapter` and the production lanes
share another, so each machine sees the radial State its own IC writes produce: a wrong IC shows up as a wrong swing on the
next tick, not only as a wrong field.

Compared every tick, bit for bit (floats through `std::bit_cast`): every machine field, the radial IC, the radial State
(timer, sequence, body state, hit targets), the projectile IC and every slot, and the two mock adapters' body transforms and
velocities. The first difference stops the run and is printed as `[MachineDifferential.firstDivergence]` with the tick, the
character, the field and both values. The pairing invariant, `m_activeAttackSequence` equal to the radial IC's
`activeAttackSequence`, is checked every tick on the production lane; its first violation prints as
`[MachineDifferential.firstPairingViolation]`.

## 3. The inputs

A splitmix64 stream seeded with `kClosedLoopSeed` (`0xA0A0'2026'1207'0001`) drives 120 000 ticks (`kClosedLoopTicks`) per
character. Per tick, per character:

- **Buttons:** each button toggles with probability 0.07; both go down together with 0.02, both up with 0.03. Held presses
  therefore last several ticks, which the held-projectile and dual-press paths need.
- **Aim:** changes with probability 0.04, between exact `simFrame::kForward`, its negation, tilted aims and random unit vectors,
  so the direction classifier's exact-axis cases are hit.
- **Move:** changes with probability 0.06, between forward, back, the near-back edge at pi/8, the two perpendiculars, random
  directions and a zero stick, so every swing classification is reachable.
- **Actions:** the Hadouken action id with probability 0.025; an unrelated action id with 0.005.
- **Capsule and ground:** the capsule random-walks and the ground normal switches between flat and tilted, so the IC writes that
  read them see varied values.

## 4. The inbound events

Events are injected only when the game could produce them, because an unreachable event makes the two machines disagree about
something no player can do:

- **A hit** at any time, with probability 0.004, as knockback or stun with a random dwell.
- **A guard block** only while that character's radial is in a Damaging segment, with probability 0.015. The mock physics does
  not rotate the weapon, so "Damaging" is read from the authored sequence (`radialIsDamaging`): the radial's sequence is the
  IC's, and its timer lies in a segment whose state is Damaging.
- **Projectile outcomes** (hit, blocked by guard, cancelled) on alive slots, with probability 0.01 per slot.

## 5. Coverage

The test prints `[MachineDifferential.coverage]` and checks floors. At the pinned seed it reaches: swing starts per sequence
(0, 1, 2, 3, 4) = (996, 761, 0, 0, 1472); 38 follow-up chains; 965 dual-press restarts; 270 dual-press queued chains; 877
Hadouken launches that are not repeats (`hadoukensFromIdle`); 97 Hadouken repeats; 636 held-projectile presses at Idle; 50
follow-ups deferred by a held-projectile press (`heldProjectileDeferredFollowUps`); 576 guard flinches; 955 hit flinches; 974
projectile spawns. Sequences 2 and 3 start only as follow-ups, never from Idle, so their swing-start count is zero by design.

`heldProjectileDeferredFollowUps` counts guard G-09's path (`followUpPressSequence`), closed loop only. It is read from the
production lane before the machine steps, and counts a tick when the follow-up block runs on a held-projectile press
(`wantsHeldProjectile`), which `followUpPressSequence` turns into no press, and the press would otherwise have queued a
follow-up: the machine is Attacking with no inbound hit or guard block, the radial timer is above 0.3, nothing is queued, the
dual press does not apply, and the side the classifier gives the press is a follow-up of the radial IC's sequence
(`followUpSequenceFor`). Added by task A0b (A0a review, N3); its floor is 25. The open-loop stress pass does not count it,
so its coverage line prints `heldProjectileDeferredFollowUps=notCounted` (task A0c, A0b review N4).
Each floor is about half the observed count, so a change that silently stops exercising a path fails the test instead of
passing it with nothing compared.

## 6. The open-loop stress pass

`DAttack.MachineDifferential.OpenLoopStressMatchesTheLegacyMachine` runs with `kOpenLoopSeed` (`0xA0A0'2026'1207'0002`) for
120 000 ticks. It does not run the radial `integrate`: each tick it overwrites both lanes' radial State with the same fuzzed
sequence and timer, and it injects guard blocks at any time. That reaches machine states the closed loop cannot (a guard block
outside a Damaging segment, a timer that jumps), which makes it a useful stress pass but not a judge: a divergence here can be a
difference in unreachable behaviour. No poison arm is judged by it.

## 7. The poison arms

The arms of the task are applied to the production machine in a scratch edit and reverted. With the pinned seed the closed
loop diverges first at: (i) the Hadouken writes `InvalidAttackSequenceId` to the radial IC, tick 5; (iii) the chain skips
`setRadialSimulationInitialConditions`, tick 121; (ix) the Idle order reversed, tick 12, on the first press held with a
projectile request.

G-09's path, checked in task A0b. With `wantsProjectile(playerInput)` replaced by `false` in `followUpPressSequence`, the
closed loop diverges first at tick 5453, character 1 (`machine.m_queuedAttackSequence`, legacy 4294967295, production 2): a
press with the Hadouken action id, so `heldProjectileDeferredFollowUps` is still 0 there. With only the held-press half
dropped (the test becomes `triggeredActionId == kHadoukenActionId`), the first divergence is tick 20611, character 1, the same
field, and the counter reads 1 when the run stops there.

⚠ Since og-brawler-feature-separation task A14 the projectile test is not in `followUpPressSequence`: the core computes it
once per `Attacking` tick (`pressClaimedByAnotherAttack`, `DAttackMachineSimulation-guards.md` G-09) and passes it in. A14
re-ran the first poison in its new form, `false` for the claim at the radial's call: the closed loop diverged first at tick
5453, character 1, on the same field with the same values, and the open loop at tick 685.

Arm (ii), the follow-up block moved before the dual press, does not diverge, and cannot: in today's code it is an equivalent
mutant. Both blocks read `attackTimer` through a const reference to the radial State, and neither writes it. The dual-press
restart needs a timer below 0.1 and the follow-up needs one above 0.3, so they never run on the same tick. When the timer is
above 0.3 and both buttons are down, the dual press writes queued sequence 4 unconditionally: in today's order the follow-up then
sees a queued sequence and does nothing; in the swapped order the follow-up queues its sequence and the dual press overwrites it
with 4. The State is the same either way; only the log lines differ.
