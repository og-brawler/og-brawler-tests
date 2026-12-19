<!-- SPDX-License-Identifier: BUSL-1.1 -->
# SameTickPrecedenceTest — rationale

Source: `SameTickPrecedenceTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag. It pins what a
target takes when two attacks reach it on one tick, across the two attacks, through the production systems. Every
case was written for og-brawler-feature-separation task A12b (2026-12-09), which made the routing system apply the hit
events the attacks report in the order of `brawlerAttack::orderForApplication` (`BrawlerHitRoutingSystem-rationale.md`
§3 and §6), and is A12's pins 1 to 5.

## 1. Why these cases

`HitEventOrderTest.cpp` pins the order function's keys on hand-made events. These cases pin the outcome on the shipped
rows, with each attack's detection and report in the loop, so that a row's precedence, the call of the order function,
routing's clear of the reports and the projectile's start-of-tick choice are each seen from the inbound slice the
machine reads. Every outcome is the one the five routing branches gave before A12b; the cases make it the precedence's.

## 2. The rig

`run<Exec>(scene)` builds an og-simulation `SimulationSystemsExecutor` over the two detection systems and the routing
system with `systemsFromServices`, from two stateless adapters, and fires its `preIntegrate` directly:

* **The executors.** `ShippedExec` lists the radial's detection system, the projectile's and routing, as
  `BrawlerComposition::Systems` does; `SwappedExec` lists the two detection systems in the other order. Pin 4 uses the
  second as a rig list rather than a scratch `Systems`, so the swap is a committed pin that runs on every build.
* **The characters.** The target is id 3 with root body 50. An attacker `i` has root body `60 + i`; a swinger's radial
  query volume is `70 + i`, a shooter's projectile volume `80 + i` and its shot's body `90 + i`. Ids start above 0
  because `SimCharacterId` 0 is "no character", and the radial detector's ledger, value-initialised to 0, would treat
  a target 0 as already hit. Every character is registered through the executor, which fills routing's map and the
  radial's target-id map.
* **The adapters.** The physics adapter returns identity transforms. The query adapter answers an overlap of any radial
  or projectile volume with one body hit on the target's root at `(0, 0, -1.5)`, while `overlapsTarget` is set.
* **The steps.** Passes 0 and 1 fire with no overlap. A swinger integrates its swing press (attack 1 and its stick) on
  tick 0 and the release on tick 1, so on tick 2 the swing is in its damaging segment. Before pass 2 the overlap is
  switched on, each shooter's slot 0 is posed live (`spawnTick` 2, `spawnDir` `(0, 0, -1)`) and, for the flinch scene,
  the target's machine `State` is posed `HitFlinch`. Pass 2 is the hit pass; pass 3 fires with no overlap.
* **The outcome.** After pass 2: the target's inbound slice, the number of radial hits and projectile hits the detectors
  wrote, and whether every `ReportedHits` is empty. After pass 3: the target's slice again and the reports again.
  `sameSlice` compares every field of the slice.

## 3. The cases

| case | the scene | what it checks |
|---|---|---|
| `DAttack.SameTickPrecedence.ASwingAndAShotOnOneTickTakeTheShot` (pin 1) | shooter 1 and swinger 2 (right stick) on the target; the shooter's id is the lower, so the attacker id alone would pick the swing | `REQUIRE`s one radial and one projectile hit, both single-attack scenes hit, and their slices differ; the slice equals the shot-only scene's, differs from the swing-only scene's, and its kind is `m_projectileHitReaction`'s |
| `DAttack.SameTickPrecedence.TwoSwingsOnOneTickTakeTheHigherAttackerId` (pin 2) | swingers 1 (left stick) and 2 (right stick) | `REQUIRE`s two radial hits and that the two single swings give different slices; the slice equals swinger 2's alone |
| `DAttack.SameTickPrecedence.AShotOnATargetFlinchingAtTheStartOfTheTickTakesTheOnFlinchRow` (pin 3) | shooter 1 on a target posed `HitFlinch` | `REQUIRE`s the hit and that the two projectile rows differ in kind; the slice has the on-flinch row's kind and speed, and the same shot on an idle target has the hit row's kind |
| `DAttack.SameTickPrecedence.TheDetectionSystemsInTheOtherOrderGiveTheSameReactions` (pin 4) | the three scenes on `SwappedExec` | pins 1 to 3's checks pass on the swapped list, and each scene's slices after pass 2 and pass 3 equal the shipped list's |
| `DAttack.SameTickPrecedence.EveryReportIsEmptyAfterThePass` (pin 5) | pin 1's scene | `REQUIRE`s the hit; every report is empty after pass 2; pass 3 hits nobody and leaves every report empty |

## 4. Seen failing

Each arm is a scratch edit of A12b's product, built, run and restored byte-identical (copy, then `touch`):

| arm | the edit | what failed |
|---|---|---|
| 1 | both projectile rows back at `SameTickPrecedence::Normal` (`ProjectileStaticData.h`) | pins 1 and 4: `CHECK( sameSlice(both.target, shotOnly.target) )` false, and the two checks after it. The static data field oracle failed on exactly the two records |
| 2 | the call of `brawlerAttack::orderForApplication` removed from routing, so events are applied as gathered | pins 1 and 4, as arm 1: the shot (attacker 1) is gathered before the swing (attacker 2) and the swing is applied last |
| 3 | routing's clear of the reports removed | pin 5: `CHECK( outcome.reportsEmpty )` false, and on the next pass `CHECK_FALSE( outcome.targetNextPass.wasHitThisTick )` with `!true`: the hit is applied again. Six `HitRouting.*` cases failed too |
| 4 | the projectile report's flinch test reading the target's inbound `wasHitThisTick`, the previous pass's slice, in place of its machine `State` | pins 3 and 4: `flinching.target.reactionKind == staticData.m_projectileHitOnFlinchReaction.kind`, `0 == 1`. Four existing on-flinch cases failed too |

The same cases passed on the shipped tree before and after each arm.
