<!-- SPDX-License-Identifier: BUSL-1.1 -->
# AttackStateTransitionTest — rationale

Source: `AttackStateTransitionTest.cpp`. This file has no guards document: nothing in it carries a
`⛔` tag.

## 1. What this file is for

Pins for the attack state machine's transitions between attacks (`dAttackMachineSimulation::integrate3`),
added by og-attackstatetransition-cleanup. og-brawler-feature-separation task A24b moved the cases by
feature, each file with its own rationale: the swing's to `Attacks/Radial/RadialAttackStateTransitionTest.cpp`,
the projectile's to `Attacks/Projectile/ProjectileAttackStateTransitionTest.cpp`, and the ones that read
both attacks to `Attacks/Interaction/InteractionAttackStateTransitionTest.cpp`. This file keeps the one case
whose subject is core, task 1's pin of the stick matcher's predicate (§3). The section numbers are the
original file's.

Tags: `[DAttack]` puts every case in the `[@og]` whitelist; `[AttackTransitions]` selects them on
their own.

## 2. The helpers

The case needs no character. It uses two of the original rig's helpers: `stickAt`, a stick at an
aim-relative angle in the convention of `InputSequence.h` (0 is the aim, `+π/2` is right of it, `π` is
dead-back), and `degrees`. The step it tests the predicate with is the shipped back-shortcut step,
`kBackShortcutStep`: the case reads it as a fixture, and its tolerance is the boundary it probes.

## 3. Task 1 — rapid fire while back + attack 2 are held

| case | what it pins | on the code before task 1 |
|---|---|---|
| `DAttack.AttackTransitions.StickMatchesStepAtTheBoundaries` | `inputSequence::stickMatchesStep` 0.1° inside and outside the tolerance on both sides, below and above the deadzone, the zero stick, an aim with a vertical component, a stick with a vertical component, an aim with no horizontal part | passed (it tests the new predicate only) |

It passes on both sides of the change by construction: it pins the predicate, and
`StickMatchesStepIsTheMatchersPerFrameTest`, in the projectile's file, pins its agreement with the matcher,
so that the two cannot drift apart later.
