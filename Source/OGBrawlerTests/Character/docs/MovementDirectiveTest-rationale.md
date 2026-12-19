<!-- SPDX-License-Identifier: BUSL-1.1 -->
# MovementDirectiveTest — rationale

Source: `MovementDirectiveTest.cpp`. Added by task A19 of the og-brawler-feature-separation initiative. It pins the
movement directive (`MovementDirective.h`, and its rationale in og-brawler's `MovementDirective-rationale.md`): the value
the movement simulation reads instead of the attack machine's `State` and the hold-guard bit.

## 1. The truth table

`MovementDirective.EveryRowIsTheOldPredicates` builds a machine `State` for every row of four machine states
(`kDAttackStateCount` is asserted to be 4) × both reaction kinds × both `rooted` values × four end ticks (0, 1, 4242 and
the largest `uint32_t`): 64 rows. On each row it compares `brawlerCharacter::directiveOf(machineState, rooted)` with the
movement simulation's expressions as they were before A19, written out in the test rather than called, so a change to
the moved predicates cannot change the expected side too:

- `frozen` against `(flags & kInputFlagHoldGuard) != 0u || ((HitFlinch && Stun) || GuardFlinch)`, with the flags byte
  holding the bit exactly on the rooted rows;
- `launched` against `HitFlinch && Knockback` (movement's `committed`);
- `locked` against `Attacking`;
- `attackEndTick` against the machine's `m_attackEndTick`.

It then counts the rows on which each field is true (44, 8 and 16), so a table that compared two constant functions
would fail: every rooted row is frozen (32), and of the unrooted rows the `GuardFlinch` ones (8) and the `HitFlinch` +
`Stun` ones (4); `launched` is the `HitFlinch` + `Knockback` rows (8); `locked` is the `Attacking` rows (16).

## 2. `rooted` against the old bit test

`MovementDirective.RootedIsTheOldBitTestOnEveryFlagsByte` sets each of the 256 flags bytes on a `SyncedPlayerInput`, copies
it into movement's `PlayerInputView` with `from()` (the path the byte took into movement before A19), and compares the
old test on the view's byte with `brawlerGuard::rootsCharacter` on the input. Half the bytes have bit 0, so 128 are
rooted.

## 3. The machine edge

`MovementDirective.MovementStillDeclaresTheMachineEdge` checks at compile time that movement's `Dependencies::External` is
still `ExternalDeps<const dAttackMachineSimulation::State&>`, and that og-simulation's list-level check,
`findFirstListViolation`, accepts the brawler's shipped list (`simulatableBrawler::SubSimulations`) and a machine-state
owner before movement, and rejects movement before that owner with an `ExecutionOrderViolation` naming movement
(index 0) as the consumer and the owner (index 1). The owner is a one-slice stand-in, as in
`BrawlerRingoutSimulationTest.cpp`, so the check isolates this one edge. Every call is told the brawler's derived
composite (`simulatableBrawler::DerivedState`); the shipped order is checked as the list, not as the tuple
`ExecutionOrder`, because a tuple carries no `IntegratesBefore`. Until task P1 the three calls were the raw
`compositeDetail::findFirstViolation`, with the same results.

## 4. Tags

The cases carry `[BrawlerMovement]`, which the module's `[@og]` alias lists, and `[MovementDirective]`.
