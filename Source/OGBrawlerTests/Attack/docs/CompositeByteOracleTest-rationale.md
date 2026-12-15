<!-- SPDX-License-Identifier: BUSL-1.1 -->
# CompositeByteOracleTest — rationale

Source: `CompositeByteOracleTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag. It is the byte oracle
of the og-brawler-feature-separation initiative (task A0a; design rev 3, §8 item 2).

## 1. What it proves

The separation may move fields between sub-simulations, but the State that crosses the wire must stay byte for byte what it
was. The goldens compare positions and metrics; they do not see a field that moved inside the State composite, or one that is
written in a different order but to the same values on the sampled ticks. This oracle sees both.

## 2. The pinned hash

`DAttack.CompositeByteOracle.FlatGoldenStateBytesArePinned` and `DAttack.CompositeByteOracle.SlopeGoldenStateBytesArePinned`
run the flat and the slope golden scenarios on real Jolt through `goldenTraceScene::Scene`, the harness the goldens use, with no
nudge and gravity scale 1. On tick 0 and after every step, each character's State is written with
`writeCompositeToSyncedBuffer`, the function the correction buffer uses, into a byte sink. The bytes feed a chained 64-bit
FNV-1a hash, with the tick, the character id and the byte count mixed in before each block, so a moved boundary changes the
hash even when the bytes would line up.

The test pins the bytes per tick (both characters together) and the running hash every 100 ticks and on the last tick:

| Scenario | Ticks | Bytes per tick | Final hash |
|---|---|---|---|
| flat | 600 | 692 | `0x07DE68D47B7CB15E` |
| slope | 1480 | 2422 | `0x4CF41CEFBC7A1CE0` |

On a mismatch it prints the whole table it measured (`[CompositeByteOracle.table]`, ready to paste) and names the first
checkpoint that differs, which bounds the first differing tick to a 100-tick window.

The flat scenario is copied as this file's own `FlatScenario`: the golden test keeps its scenario type in an anonymous
namespace. The copy reads every value from `GoldenTraceScenario.h` and the flat script's header,
`InteractionGoldenTraceScenario.h`, so the two cannot drift apart. The slope scenario is used
directly. The two Jolt cases compile only where the test target links og-simulation-jolt, as the golden tests do.

The hash is the tree's own: it pins this build of the State composite on Win64, the platform the goldens are recorded on. A
deliberate layout change re-pins it, and the notes of that task say why. og-brawler-feature-separation task X1 (2026-12-15) re-pinned both scenarios when Pulse's State (21 B per character) was appended: 650 to 692 and 2275 to 2422 bytes per tick; its notes record a run with Pulse's slice trimmed from each character's bytes that matched the earlier pins at every checkpoint.

## 3. The replay round trip

`DAttack.CompositeByteOracle.ReplayWithASwingAndAHadoukenIsBitEqual` follows `SimulatableBrawlerTest.cpp:944`: an authority
and a client, each a `SimulatableBrawler` on mock adapters, run the same inputs to tick 12, mid-swing. The client's attack
slices (machine, radial IC and State, projectile IC and State) are then overwritten with wrong values, the authority's State
is adopted through the correction buffer (`correctionStateBuffer::write` and `readInto`, buffer pre-filled with `0xCD`), and
both peers replay ticks 13 to 140. The window holds a second swing, a Hadouken and its projectile spawn; the test counts them
on the authority and requires at least one of each, so a change that stops them happening cannot pass with nothing replayed.
The client's State bytes equal the authority's on every replayed tick.

## 4. Seen failing

Swapping the radial IC and the radial State in the State composite (a scratch edit of `SimulatableBrawlerTypes.h`) keeps the
byte count and changes the first checkpoint of both scenarios: flat at tick 100 `0xCCAAC352850E8361` against the pinned
`0x1AC6C7C4E7D4208D`, slope at tick 100 `0xFF5C7FFC637E6045` against `0x755534ED8B6B68CD`. The replay round trip still passes
under that edit, as it should: it compares two peers built from the same layout.
