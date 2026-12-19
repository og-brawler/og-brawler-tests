<!-- SPDX-License-Identifier: BUSL-1.1 -->
# StaticDataFieldOracleTest — rationale

Sources: `StaticDataFieldOracleTest.cpp` and its recorded data `StaticDataFieldOracle.inl`. This file has no guards document:
nothing in the test needs a `⛔` tag. Added by task A7 of the og-brawler-feature-separation initiative, and reused by A8.

## 1. What it proves

A7 moves the authored literals of `simulatableBrawler::StaticData` out of its constructor into factory functions, and A8
regroups the members into per-feature aggregates. Both are meant to leave every value where it was. The goldens and the
byte oracle see the static data only through what a scenario happens to exercise; this oracle reads every field directly.

`SimulatableBrawler.StaticDataFieldOracle.EveryFieldIsTheRecordedBits` default-constructs `simulatableBrawler::StaticData`,
as the other tests do (the five movement parameters take their defaults), walks it into a list of fields, and
compares the list, in order, with the one recorded in `StaticDataFieldOracle.inl`. Each field is one `CHECK` of a string
holding its path, its kind and its bits, so a failure prints the field's path with both values.

| Kind | Bits recorded |
|---|---|
| `f` | a float's 32 bits (the failure also prints its value) |
| `u` | an unsigned integer |
| `b` | a bool, 0 or 1 |
| `e` | an enumerator's underlying value |
| `n` | a container's size |

The record was taken on the tree before A7's move (og-brawler-unreal `a2da384`) and is not re-recorded by A7.
Task A12a re-recorded it once, with the same source line, for a layout change of the reaction rows (§2); every record
the old layout and the new one share kept its line. Task A12b re-recorded it once more, with the same source line,
for a value change: the projectile's two rows became `SameTickPrecedence::Overriding`, so exactly two records
changed, `m_projectileHitReaction.sameTickPrecedence` and `m_projectileHitOnFlinchReaction.sameTickPrecedence`,
`e 0` to `e 1`; the field count stays 392. A12b's arm 1 (the two rows back at `Normal`) fails this case on exactly
those two records.

## 2. The fields

The paths are today's member names, which A8 keeps as reference members, so the record stays valid across A8.

- `m_attackCircle`: its six members.
- `m_attackSequences`: the size, then per sequence the attack points (time, angle, state) and the members the sequence's
  constructor derives from them: the accelerations, the velocities at the points, the time to reach zero velocity, the
  rotation axis and the 16 entries of the rotation-axis-to-turn-axis matrix.
- `m_hitReactions`: the size, then per row its core reaction's `kind`, `knockbackSpeed` and `lockoutDuration`, the
  row's `directionSource` and `authoredDirection`, and the core reaction's `sameTickPrecedence`. Since A12a a row is a
  `brawlerRadial::MeleeHitReactionSpec` that holds the core `HitReactionSpec` as `reaction`; the records keep their old
  paths (`m_hitReactions[i].kind`, not `m_hitReactions[i].reaction.kind`) and their old order, and
  `sameTickPrecedence` comes last in each row's group (`collectMeleeReaction`).
- `m_projectileHitReaction` and `m_projectileHitOnFlinchReaction`: the four members each (`collectReaction`). Until
  A12a a projectile row also had `directionSource` and `authoredDirection`; A12a moved them to the melee row, so their
  8 records were removed, and each row gained `sameTickPrecedence`.
- `m_attackSimulationStaticData`: whether its sequences and circle are this object's own `m_attackSequences` and
  `m_attackCircle` (it holds references to them).
- `m_projectileStaticData`, `m_movementStaticData` and `m_ringoutStaticData`: every member, the derived ones included
  (the movement's `cosMaxSlope`, `hoverStiffness` and `hoverDamping`), and each spawn point.

`m_guardSimulationStaticData` has no field. A `static_assert` that the type is empty stands for it.

The record holds 392 fields (393 before A12a: 8 removed, 7 added). The case makes 394 assertions: a `REQUIRE_FALSE` that the record is present, a `CHECK` that
the two lists have the same length, and one `CHECK` per field.

## 3. Completeness

A field added to one of the leaf types would be missed silently, so the test pins the size of each type whose members it
lists: `DAttackCircle` (24 bytes), `DAttackRadialSequencePoint` (12), `HitReactionSpec` (16),
`brawlerRadial::MeleeHitReactionSpec` (32), the projectile's static data (28), the movement's (96) and the ring-out's
(104). A member that grows the type changes the size, and the build fails with a message asking for its row. A member
that fits into padding does not: `HitReactionSpec` has 6 bytes of padding, `MeleeHitReactionSpec` 3 of its own, the
movement's static data 2 and `DAttackCircle` 3, so a new `bool` or `uint8_t` there keeps the size and is
not listed. `DAttackRadialSequence` holds three vectors, whose size depends on the standard library, so it is not
pinned that way; its members are listed by name in the test.

The circle's and the sequence's members are private. The test reads them through pointers to members named in explicit
template instantiations, where access checking does not apply. Renaming or removing one of those members fails the build.

## 4. Recording

`SimulatableBrawler.StaticDataFieldOracle.Record` (hidden tag `[.StaticDataFieldOracleRecord]`, outside `[@og]`) builds
the static data twice, requires the two walks to agree, and writes `StaticDataFieldOracle.inl` (CRLF) into the folder
named by `OG_GOLDEN_OUT`, with `OG_GOLDEN_SOURCE` as its source line. The check case requires the record to be present:
without it, it fails rather than passing on nothing.

A new `.inl` does not make the build recompile the file that includes it through `__has_include`. After installing a
record, touch `StaticDataFieldOracleTest.cpp`.

## 5. Seen failing

Changing one angle of `m_attackSequences[0]` in the moved copy (A7's `RadialStaticData.h`, row 1, `2.f * PI / 8.f` to
`3.f * PI / 8.f`) fails 11 of the 395 assertions, the first on `m_attackSequences[0].m_attackPoints[1].angle`
(`0x3F96CBE4` against the recorded `0x3F490FDB`). The other ten are the sequence's derived members: the extra attack point
its constructor appends, the accelerations and the velocities.
