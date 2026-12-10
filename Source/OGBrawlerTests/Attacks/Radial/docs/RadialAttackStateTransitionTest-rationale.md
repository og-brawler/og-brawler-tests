<!-- SPDX-License-Identifier: BUSL-1.1 -->
# RadialAttackStateTransitionTest — rationale

Source: `RadialAttackStateTransitionTest.cpp`. This file has no guards document: nothing in it carries a
`⛔` tag.

## 1. What this file is for

Pins for the attack state machine's transitions between swings (`dAttackMachineSimulation::integrate3`),
added by og-attackstatetransition-cleanup: task 2's same-side fast follow-up cases (§4) and task 4's pin of
the swing's guard-block recoil (§5).
og-brawler-feature-separation task A24b split these cases out of `AttackStateTransitionTest.cpp`, by feature; the section numbers are that file's.

Tags: `[DAttack]` puts every case in the `[@og]` whitelist; `[AttackTransitions]` selects them on
their own.

## 2. The rig

`FAttackRig` drives one `SimulatableBrawler` through `SimulatableBrawler::integrate`, the same
character across ticks. Since task 4 the character lives in a `SimulationObjectStorage` (id 0), so the
rig can run the production routing system, `brawlerHitRouting::System`, over it (`character` is a
reference into the storage). The file has its own two stateless adapter mocks. Task A24b copied the rig
from `AttackStateTransitionTest.cpp` without the other attack's parts, which no case here reads.

* **Ticks start at 1**, the original rig's convention.
* **The input.** `aim` (forward by default), `moveWorld` and `moveStick` persist across ticks; `tick`
  takes the two buttons and the matcher's `triggeredActionId` for that tick. `holdStick(angle)` sets
  the stick at an aim-relative angle in the convention of `InputSequence.h` (0 is the aim, `+π/2`
  is right of it, `π` is dead-back).
  `moveStick` is set to the forward and right components of `moveWorld`, so the classifier's
  magnitude gate and the matcher's read agree.
* **The inbound slice is cleared after every tick**, the one-shot reset the routing pass performs in
  production. A case that delivers a hit or a block writes the slice before its tick.
* **`dt`** (task 4) is a rig member, `1.f / 60.f` by default. `tick` uses it, so a case can run at the
  engine's fixed step 0.016667 as well.
* `everIn(state)`: whether any recorded tick was in that state.
* **The log.** The rig installs an `ogblog` sink for its lifetime and restores the previous one in
  its destructor. `logLinesContaining` counts captured lines.
* **One `TickRecord` per tick**, read after the tick: machine state, active and queued sequence, end
  tick, and one derived flag.
  * `fired`: `Attacking`, the active sequence is `brawlerRadial::kOtherAttackStarted` (the radial's name
    for the sentinel the original rig read; the two are equal), and `m_timeInCurrentState` is exactly 0:
    the other attack started on that tick. `RightSwingFollowUpWithAttack2` reads it to show that the
    held attack 2 only ever chains the swing.
* **Task 2's readers** (over `history`, which a case may clear to start counting afresh):
  * `swingSequences()`: the active sequence of every swing start, in order. A swing starts on a tick
    that is `Attacking` on a real sequence when the tick before was not, or held another sequence, or
    another end tick. A chain into the same id (3 → 3) is still a new start, because the chain
    rewrites the end tick.
  * `queuedSequences()`: every queued sequence seen, consecutive repeats folded.
  * `trace()`: one token per tick, `tick:State/active`, with `q<N>` for a queue and `O` for
    `kOtherAttackStarted`. Every case prints it on failure.
  * `run(n, left, right)` holds the buttons for `n` ticks.
* **The authored follow-up ids are literals in the test** (`kAuthoredRightFollowUp` 2,
  `kAuthoredLeftFollowUp` 3), not the header's constants, so that the behaviour cases compiled on the
  code before task 2; the interaction file checks that the header's `kRightFollowUpSequenceId` and
  `kLeftFollowUpSequenceId` equal them. `kRightOfAim` (+π/2)
  and `kLeftOfAim` (−π/2) are the sticks `dAttackDirection::classify` calls right and left; every case
  `REQUIRE`s the classifier's answer before it relies on it.

## 4. Task 2 — the same-side fast follow-up

The machine side is described in `DAttackMachineSimulation-rationale.md` §14 and guards G-09 and G-10.
⚠ Since og-brawler-feature-separation task A14, G-10 is `RadialMachine-guards.md` G-05, and G-09's classify
half is `RadialMachine-guards.md` G-06.
"Before task 2" is the code as task 1 left it. Attack 1 is `attackLeft` and attack 2 is `attackRight`.

| case | what it pins | on the code before task 2 |
|---|---|---|
| `DAttack.AttackTransitions.LeftSwingFollowUpWithAttack1` | left stick + attack 1 held: swings 1, 3, 3 | **failed**: swings `{ 1, 1, 1, 1, 1 }`, every swing restarted from `Idle` |
| `DAttack.AttackTransitions.RightSwingFollowUpWithAttack2` | right stick + attack 2 held: swings 0, 2, 2, and the other attack never starts (`fired` is never set) | **failed**: `{ 0, 0, 0, 0, 0 }` |
| `DAttack.AttackTransitions.PreviouslyWorkingFollowUpsStillChain` | right + attack 1: 0, 2, 2; left + attack 2: 1, 3, 3 | passed: these are the two pairings the button-keyed rule got right |
| `DAttack.AttackTransitions.OppositeOrForwardPressIsNotAFollowUp` | after one tick of a side swing, the stick moves to the other side, forward, or neutral, the button still held: nothing is queued, the machine is `Idle` on the swing's end tick, and the next swing is the classified one (other side, or 4). Both buttons × both sides × three sticks | **failed** on the 6 rows where the button matched the old rule (right + attack 1, left + attack 2): the follow-up was queued anyway |

## 5. Task 4 — the swing's guard-block recoil is unchanged

The machine side is described in `DAttackMachineSimulation-rationale.md` §7.2 and §15, and in
guard G-04's retirement (`DAttackMachineSimulation-guards.md` §R). "Before task 4" is the code as task 2
left it.

| case | what it pins | on the code before task 4 |
|---|---|---|
| `DAttack.AttackTransitions.MeleeGuardBlockRecoilIsUnchanged` | a guard block on a side swing's tenth tick: `GuardFlinch` on the block tick, `Idle` exactly 18 ticks later, at both `dt` values | passed, 18 (the measurement this pin was taken from) |
