<!-- SPDX-License-Identifier: BUSL-1.1 -->
# MotionTableTest — rationale

Source: `MotionTableTest.cpp`. This file has no guards document: nothing in the test needs a `⛔` tag. Added by task A15
of the og-brawler-feature-separation initiative, for A15 and A16.

## 1. What it proves

A15 moves the three Hadouken motions out of the motion table's initialiser in `GameMotions.h` into named constants in
`ProjectileMotions.h`, and the table lists them by name. A16 replaces the table with a function that returns the
projectile's motions. Both are meant to leave the motion table the matcher reads exactly as it was: the same motions, in
the same order, with the same values. The order is part of the table: `inputSequence::matchSequence` keeps the first of
two matching motions with the same step count, because a later one replaces it only with more steps. Today all three
motions carry the same action id, so the order does not change what fires; the test pins it anyway, so that neither step
reorders the table unseen.

`InputSequence.MotionTable.GameMotionsIsTodaysTableElementForElement` compares `brawlerAttack::gameMotions()` with a copy of the table as
it was before A15, written literally in the test as `kTodaysTable`. For each motion it compares:

| Field | Compared as |
|---|---|
| each step's `targetAngle` | its 32 float bits |
| each step's `angleTolerance` | its 32 float bits |
| each step's `maxGapFrames` | the integer |
| the step count | the integer |
| `requiredButtonEdge` | the integer |
| `windowAfterFinalStep` | the integer |
| `actionId` | the integer (today `1`, `inputSequence::kHadoukenActionId`) |

Each motion is one `CHECK` of two strings built from those fields, so a failure prints the motion's index with both
descriptions. The table size is a `REQUIRE`.

## 2. The recorded values

The copy was written from `GameMotions.h` at og-brawler-unreal `4e7526f`, before A15's move:

| Index | Steps (angle) | Edge | Window | Action |
|---|---|---|---|---|
| 0 | `Back`, `DownBack`, `Down` | `0b01` | 6 | 1 |
| 1 | `Back`, `UpBack`, `Up` | `0b01` | 6 | 1 |
| 2 | `Back` (the back-shortcut step) | `0b10` | 6 | 1 |

Every step has the tolerance `inputSequence::pi / 8.f` and 8 gap frames. The angle bits are those of the named angles in
`inputSequence::angle`, computed in float the way the compiler evaluates them: `Back` `0x40490fdb`, `DownBack`
`0x4016cbe4`, `Down` `0x3fc90fdb`, `UpBack` `0xc016cbe4`, `Up` `0xbfc90fdb`; the tolerance is `0x3ec90fdb`. The test
passed on the tree before the move, which is what makes these the values of that tree.

## 3. What it does not cover

The test reads the table's values, not how the matcher uses them. The matcher's behaviour is covered by
`InputSequenceTest.cpp`, `MotionMatcherSourceTest.cpp` and the goldens.
