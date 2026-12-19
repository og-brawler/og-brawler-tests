<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `HitEventOrderTest.cpp` — rationale

What the file tests. The file holds no fence; it carries no tags.

**Provenance.** Written by og-brawler-feature-separation task A12a (2026-12-09), which added the core hit-event pieces
`HitEvent.h` and `HitTargets.h` with no reader. This file is their only caller until task A12b.

---

## 1. The order of application

`brawlerAttack::orderForApplication` sorts gathered events ascending by precedence, attacker id and `attackId`, and
keeps equal keys in their gathered order (`HitEvent-rationale.md` §3). Each event carries a tag in
`targetRootBodyId`, so a case compares the tags in order.

| case | what it checks |
|---|---|
| `HitEventOrder.PrecedenceIsTheFirstKey` | two `Overriding` events from attackers 1 and 0 come after two `Normal` events from attackers 7 and 4, whatever their attacker ids and attack ids |
| `HitEventOrder.AttackerIdIsTheSecondKey` | three `Normal` events come out in attacker id order, against their attack ids |
| `HitEventOrder.AttackIdIsTheThirdKey` | three events of one attacker come out in attack id order; an event of a lower attacker id comes first whatever its attack id |
| `HitEventOrder.EqualKeysKeepTheOrderTheyWereReportedIn` | 240 events over 12 key classes: no key goes down, and within a class the gathered order holds |
| `HitEventOrder.ReportedHitsReservesAndGrowsPastTheReservation` | a new `ReportedHits` is empty, not guard-blocked, has reserved `kReportedHitsReservation` events, and takes a ninth |

The stability case uses 240 events because a standard library's `std::sort` may sort a short range by insertion,
which is stable; a short range would not tell the two apart.

**Seen failing (A12a).** The precedence key removed from the comparison fails `PrecedenceIsTheFirstKey` (the events
then come out in attacker order, `104 101 103 102` instead of `103 102 104 101`). `std::sort` in place of
`std::stable_sort` fails `EqualKeysKeepTheOrderTheyWereReportedIn`. A12a's notes quote both.

## 2. `HitTargets`

A three-character roster in the production storage (`SimulationObjectStorage`), added in
the order 2, 0, 1 with root bodies 20 + id. Since og-brawler-feature-separation task P5 each case builds its list
from a view `makeSystemView` makes for a declaration of the one constant `HitTargets` reads: the handles in
ascending id (the storage projected to a `StorageView` until then).

| case | what it checks |
|---|---|
| `HitTargets.FindsACharacterByItsRootBody` | each root body finds its own character |
| `HitTargets.IsNullForABodyNoCharacterOwns` | a body no character owns, and body 0, find nothing; an empty list finds nothing |

Two `static_assert`s at the top of the file check that a `HitTargets` cannot be built from a temporary list and that
`findByRootBody` returns a `const` pointer to a handle (a `const SimulatableBrawler*` until P5).

All seven cases carry `[DAttack]`; the two `HitTargets` cases also carry `[SimulatableBrawler]`.
