<!-- SPDX-License-Identifier: BUSL-1.1 -->
# InteractionGoldenTraceSlopeScenario — rationale

Source: `InteractionGoldenTraceSlopeScenario.h`. This file has no guards document: nothing in the header needs a
`⛔` tag. It holds the slope scene's script, `kInputScript`, with the helpers only it uses (`guard`, `shoot` and the
aims `kTowardUpSlope`, `kTowardDownSlope`, `kTowardMinusX`, `kCGuardBlocksRightSwing` and `kCGuardBlocksLeftSwing`),
the two functions that read it (`scriptRowAt`, `inputAt`) and the scenario type `goldenTraceSlopeScenario::Scenario`
with its `static_assert`. They stay in namespace `goldenTraceSlopeScenario`, with the world, the characters, the
slots and the row helpers other tests use (`GoldenTraceSlopeScenario.h`, `GoldenTraceSlopeScenario-rationale.md`).
The harness is in `GoldenTraceScene-rationale.md`, the test in `BrawlerJoltSlopeGoldenTraceTest-rationale.md`.

**Provenance.** og-brawler-feature-separation task A25c (2026-12-10) moved these declarations here from
`GoldenTraceSlopeScenario.h`, verbatim: the script swings and fires projectiles, so it names both attacks. The
sections below moved with them from that file's docs (its §3 and two bullets of its §5).

## 1. The script

The script (`kInputScript`) gives every character exactly one row on every tick (the rows are built by the helpers
`still`, `guard`, `walk`, `shoot` and `swing`). After 60 idle ticks (`kIdleTicks`) it runs ten **slots**. A slot starts
with the crease pair's teleport (`GoldenTraceSlopeScenario-rationale.md` §4), and its action comes `kSettleTicks` (35)
ticks later (`actionTick`), by when every character has been Supported and still for at least 20 ticks (measured:
`unsettledPhaseStarts=0`, `BrawlerJoltSlopeGoldenTraceTest-rationale.md` §2). In slots 1 to 8 the A group and the
crease pair act on the same tick, 10 m or more apart. The ticks are those of the recorded trace (`slotStart`,
`actionTick`).

| slot | ticks | action | A group | crease pair | what the trace shows |
|---|---|---|---|---|---|
| — | 1–60 | — | all land and idle | F, G land at the concave crease | A's horizontal drift 0 |
| 1 | 61–240 | 96 | A right swing aimed up the fall line at B | F left swing at G | B hit at 120, slides 5.17 m along the contour; G hit at 120, thrown from the landing up the slope's plane: it launches (95 ticks Unsupported; under Legacy one tick, then a slide) |
| 2 | 241–350 | 276 | A right swing down the fall line at C | F right swing at G | C hit at 300, slides 5.17 m along the contour; G hit at 300, thrown into the landing and redirected along it, no hop (under Legacy a 0.28 m hop) |
| 3 | 351–460 | 386 | A left swing at D (aim −X) | G right swing at F | D hit at 410, slides 5.17 m down the fall line; F hit at 410, thrown into the slope and redirected up it, no hop (under Legacy 31 ticks Unsupported, a 1.96 m rise above the ground) |
| 4 | 461–640 | 496 | A left swing at E (aim +X) | G left swing at F | E hit at 520, slides 5.17 m up the fall line; F hit at 520, thrown off the slope onto the landing (13 ticks Unsupported) |
| 5 | 641–820 | 676 | B guards facing A; A overhead | F, G at the convex crease; F left swing at G | B's guard blocks the overhead; G hit at 700 by F's swing, tilted with the slope since task 36, thrown up off the plateau (119 ticks Unsupported; under Legacy along the plateau) |
| 6 | 821–930 | 856 | C guards turned for a right swing; A right swing at C | F right swing at G | C's guard blocks the swing; G hit at 880, thrown into the plateau and redirected along it, off the edge onto the slope (34 ticks Unsupported from 882) |
| 7 | 931–1040 | 966 | C guards turned for a left swing; A left swing at C | G right swing at F | C's guard blocks the swing; F hit at 990, thrown into the slope and redirected up it, over the crest (a ski jump: still airborne when slot 8's teleport takes it at 1041; under Legacy thrown onto the plateau) |
| 8 | 1041–1220 | 1076 | B fires a projectile at A | G left swing at F | the projectile hits A; F hit at 1100, thrown down the slope off the edge (43 ticks Unsupported) |
| 9 | 1221–1315 | 1256 | C guards facing A; A fires at C | — | C's guard blocks the projectile |
| 10 | 1316–1480 | 1351, 1426 | D is teleported 2 m down the fall line from C (`kFaceBelowC`); C turns down the slope and swings overhead at D (1351). A is teleported 1 m up the face from the concave crease (`kCreaseWalkStart`), walks down the fall line on ticks 1341–1400 and swings right across the crease (1426) | — | C's overhead stuns D at 1369 (D does not move); A stops with its capsule at z 10.3925, over the crease (10.3923) |

Directions in the trace's inbound hit direction are in the (forward, left) chart: (−1, 0) is +Z, down the fall line.
The knockback numbers are the test's `[GoldenTrace.slope]` line (`BrawlerJoltSlopeGoldenTraceTest-rationale.md` §3, §4
and §7). With the attacks built horizontally (the baseline, §4 there) slots 1, 2, 6, 7, 8 and 9 hit or blocked nothing
in the A group, D left the face for a tick and E hopped.

## 2. Why these numbers

- **Swing sides.** A knockback goes along the swing's tangent at the target, and the tangent depends on where the target
  is and on the swing's turning sense, not on the aim. Two targets on opposite sides of the attacker, struck by opposite
  swing sides, are thrown the same way: measured with a left swing at D and a right swing at E, both slid down the fall
  line with the same inbound direction (−1, 0). So A takes a left swing at both; D goes down the fall line and E up it.
  At the creases, with F aiming about +X, F's left swing throws G up the fall line (towards the slope or onto the
  plateau) and its right swing down; G aims about −X, so its right swing throws F up and its left swing down. Each pair
  runs up first, then down.
- **C's overhead in slot 10 (task 10).** The scenario's only overhead before it went into B's guard, so nothing showed
  that an overhead still only stuns once the swing follows the ground. D stands 2 m down the fall line from C, the same
  distance as B from A in slot 5, and the overhead lands on it. It runs while A walks to the concave crease, more than
  6 m away, and is not one of the actions the settle check reads.
