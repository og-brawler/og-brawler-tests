<!-- SPDX-License-Identifier: BUSL-1.1 -->
# CoreWireBytes — rationale

Source: `CoreWireBytes.h`. Added by task A24c of the og-brawler-feature-separation initiative (2026-12-10).
This file has no guards document: the header carries no `⛔` tag.

## 1. What `kCoreBytes` is

`kCoreBytes` is the core's share of the brawler's state composite on the wire, `simulatableBrawler::State`
(`SimulatableBrawlerTypes.h`): every slice that is not an attack feature's. At A24c it is 111 B, the sum of the guard's
`State` and `InitialConditions` (0 B each), the machine's `State` (25 B), movement's `InitialConditions` (16 B) and
`State` (61 B), and ring-out's `InitialConditions` (4 B) and `State` (5 B).

The composite's size pins in og-brawler-tests are written as `kCoreBytes` plus each attack feature's `wireSyncSize()`,
og-simulation's `compositeSyncSize` of that feature's `InitialConditions` and `State`, declared in the feature's own
sub-simulation header. None of those pins spells the total: `DAttack.SimulatableBrawler.WireFootprint`
(`SimulatableBrawlerTest.cpp`), the two ring-out tests' "costs the composite nothing" cases
(`BrawlerRingoutScoreSystemTest.cpp`, `BrawlerRingoutSimulationTest.cpp`) and the correction payload's size in
`SimPayloadBuffersBrawlerTest.cpp`, which adds the codec's 8 B header.

## 2. Where each number is pinned

- `kCoreBytes` is defined once, here. `DAttack.SimulatableBrawler.CoreWireBytes` (`SimulatableBrawlerTest.cpp`) holds
  it equal to `compositeSyncSize` of the core's slices, listed by name in the composite's wire order, with a
  `static_assert` and a `REQUIRE`. `WireFootprint` keeps the core's per-slice pins.
- Each attack feature's size is pinned in its own test folder, beside that feature's slice pins.

A deliberate core wire change edits the one line here, beside the brawler's state-version bump when one is due. The rule
for when it is due is `WireFootprint`'s `static_assert` message, and og-brawler's
`docs/SimulatableBrawlerStateVersion-rationale.md` has its history. A slice that joins or leaves the core also changes
the list in the `CoreWireBytes` case.

## 3. Seen failing (A24c, scratch edits)

- One byte (a `std::uint8_t` field, serialized) added to an attack feature's `State`: that feature's pin fails (`84 ==
  83`, with its `State` slice pin, `64 == 63`); the `kCoreBytes` pin passes, and every composite pin above builds and passes with
  no edit, because both sides of each grew by the same byte. Two other checks fire, and should, because each prices the
  bytes on the wire rather than an owner's share of them: `RoundVsPacketBudgetTest.cpp`'s encoded correction (`338 ==
  337`) and the byte oracle's bytes per tick (`CompositeByteOracleTest.cpp`, two scenes).
- `kCoreBytes` set to 112: the build is refused by six `static_assert`s, the `CoreWireBytes` case's and the five
  composite pins' (`WireFootprint`, the three ring-out cases, the correction payload).
