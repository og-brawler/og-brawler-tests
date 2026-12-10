<!-- SPDX-License-Identifier: BUSL-1.1 -->
# GoldenTraceSlopeScenario — rationale

Source: `GoldenTraceSlopeScenario.h`. This file has no guards document: nothing in the header needs a `⛔` tag. The
harness that runs the scenario is described in `GoldenTraceScene-rationale.md`, the test in
`BrawlerJoltSlopeGoldenTraceTest-rationale.md`. Written by og-ground-aligned-attacks task 3 as the baseline on a 30°
slope, while the brawler built its swings, guard and projectiles horizontally; since task 10 (the flip of the
initiative's compile-time knob, which task 14 deleted) they follow each brawler's ground, and the golden records that. Task 10 also added
three teleports and C's overhead (§3, §4). Since task 36 the brawler movement's support law v2 is the default, which
changed every crease knockback and F's stance at the convex rim (§3).
Since og-brawler-feature-separation task A25c (2026-12-10) the scene's script, with the helpers only it uses, is in
`InteractionGoldenTraceSlopeScenario.h` (`InteractionGoldenTraceSlopeScenario-rationale.md`): it swings and fires
projectiles, so it names both attacks. §3 and two bullets of §5 moved with it.

Every length, point and direction is a native literal: metres, og axes (+Y up, forward −Z, right +X), each the float
nearest the double-precision derivation given below. The static data and the box material are the flat scenario's
(`scenarioStaticData` and `staticBox` from `GoldenTraceScenario.h`: the game's defaults; friction 0.7, restitution 0.3).

## 1. The arena

- **The slope.** A box with half extents (6, 0.25, 12) (`kSlopeHalfExtents`), turned 30° about +X by
  `glm::quat(kHalfAngleCos, kHalfAngleSin, -0.f, 0.f)` = (cos 15°, sin 15°, −0, 0). Its top face normal is
  `kFaceNormal` = (0, cos 30°, sin 30°) = (0, 0.8660254, 0.5), the slope the iso camera looks straight at
  (design §1 of the initiative). Up the fall line is `kUpTheFallLine` = (0, 0.5, −0.8660254); the contour is +X.
  The centre `kSlopeCentre` = (0, 7.7834935, −0.125) is the face point `kFacePoint` = (0, 8, 0) moved 0.25 m (the half
  thickness) against the normal, so the top face contains (0, 8, 0). The face spans heights 2 to 14 (8 ± 12 sin 30°)
  and z from −10.392304 to 10.392304 (± 12 cos 30°); x from −6 to 6.
- **The landing** (`kLandingCentre`, `kLandingHalfExtents`): an unrotated box with its top at y = 2, from z = 9.392304
  to 22.392304, the same width. It reaches 1 m under the slope, so the **concave crease** at z = 10.392304
  (`kLowerCreaseZ`) has no gap: the slope's lower end face, which runs from the crease down to (y 1.567, z 10.142), lies
  inside the landing.
- **The plateau** (`kPlateauCentre`, `kPlateauHalfExtents`): an unrotated box with its top at y = 14, 8 m deep, from
  z = −18.392304 to −10.392304, the same width. The **convex crease** is at z = −10.392304 (`kUpperCreaseZ`); the
  slope's upper end face, down to y 13.567, lies inside the plateau (its bottom is at 13.5).
- The sides are open. The lowest walkable point (y = 2) is above the ring-out kill plane (−5 m).

## 2. The characters

Seven characters, ids 1 to 7 in body slots 0 to 6 (`kMaxSimulatableSlots` is 8). Each spawns `kSpawnHeight` (1.5 m)
straight above its face point; the ring-out spawn table holds the same seven points.

| character | face point | where |
|---|---|---|
| A (`kFaceA`) | (0, 8, 0) | the slope point |
| B (`kFaceB`) | (0, 9, −1.7320508) | 2 m up the fall line from A |
| C (`kFaceC`) | (0, 7, 1.7320508) | 2 m down the fall line |
| D (`kFaceD`, then `kFaceBelowC`) | (−2, 8, 0), then (0, 6, 3.4641016) | 2 m along the contour, −X; for slot 10, 2 m down the fall line from C |
| E (`kFaceE`) | (2, 8, 0) | 2 m along the contour, +X |
| F (`kLowerF`, then `kUpperF`) | (−1, 2.15, 10.132497), then (−1, 13.95, −10.305702) | along the face, 0.3 m from the concave crease, then 0.1 m from the convex one (§5) |
| G (`kLowerG`, then `kUpperG`) | (1, 2, 10.692305), then (1, 14, −10.692305) | 0.3 m from the crease on the flat side |

F and G stand 2 m apart along the contour, on either side of a crease: first the concave one, then the convex one.
Their aims (`kLowerFToG` and the others) are the horizontal directions to each other.

## 3. The script

The script (`kInputScript`), the helpers only it uses (`guard`, `shoot` and the aims `kTowardUpSlope`,
`kTowardDownSlope`, `kTowardMinusX`, `kCGuardBlocksRightSwing` and `kCGuardBlocksLeftSwing`), `scriptRowAt`, `inputAt`
and `Scenario` are in `InteractionGoldenTraceSlopeScenario-rationale.md` §1, with the slot table. The slots
themselves are this file's: after 60 idle ticks (`kIdleTicks`) ten slots follow (`slotStart`), each with its action
`kSettleTicks` (35) ticks after its start (`actionTick`). The row helpers `still`, `walk` and `swing` stay here,
because other tests use them.

## 4. Teleports

Two characters serve both creases, and each crease hit throws its target about 5 m, so F and G are put back by a
scripted teleport (`goldenTraceScene::Teleport`, `GoldenTraceScene-rationale.md` §4) at the start of slots 2 to 8, to
`kTeleportHeight` (1.2 m) above their face points; slot 5 moves them to the convex crease. A is teleported once, at the
start of slot 10, next to the concave crease: walking there from (0, 8, 0) would take 12 m, about 720 ticks. Since task
10 A's side swings hit B and C, which slide 5 m along the contour, so B is put back at the start of slot 2 and C at the
start of slot 3, before their guards are needed (slots 5 to 7 and 9); with the swings built horizontally neither moved
and the teleport only re-drops it. D, done after slot 3, is moved below C at the start of slot 10 for C's overhead.
Each teleport is a short drop (0.08 to 0.14 m) to the hover height, settled well inside the 35 settle ticks.

## 5. Why these numbers

- **The tick budget.** The scenario must stay within 1500 ticks (a `static_assert`); it runs 1480. Slots 1, 4, 5 and 8 are
  `kLaunchSlotTicks` (180) long, the others `kSlideSlotTicks` (110), `kShotSlotTicks` (95) and `kCreaseWalkSlotTicks`
  (165). The four long slots were sized at task 3 for the crease hits whose swing tangent leaves the target's ground once
  the swing follows the attacker's slope (the initiative's design §3.6: such a hit launches, about 2 s airborne): the
  next teleport comes about 2 s (121 ticks) after the hit. Task 3b predicted launches in slots 1, 4 and 8 (the crease
  windows below); slot 5 keeps its length. Measured after the flip, slot 1's launch lands on the slope the next tick,
  slot 4's is 11 Unsupported ticks and slot 8's hit falls off the convex edge for 24. Since task 13b slot 8's falls
  for 23 and the longest flight is slot 7's, 43 ticks from 990 to 1032 (slot 7 ends at 1040; it was slot 3's 31 ticks,
  `BrawlerJoltSlopeGoldenTraceTest-rationale.md` §7), each inside its slot. Since task 36 (the support law v2) the
  long flights are slot 1's, 95 ticks (120 to 214), slot 5's, 119 (700 to 818, two ticks before the slot ends), and
  slot 7's ski jump, which the slot cuts: on 1040, its last tick, F is still rising, and slot 8's teleport takes it.
- **Swing sides** are the script's (`InteractionGoldenTraceSlopeScenario-rationale.md` §2).
- **Which crease swings land (task 3b).** The melee detector measures from the attacker's weapon pivot to the target's
  root body: the radial body sits `attachmentOffset` (0.3 m up) above its capsule, and the query reports the position of
  the struck character's root, its capsule (`JoltSpatialQueryAdapter-guards.md` G-08). The hit needs that offset, along
  the swing axis, inside the ring's half thickness of 0.35 m (`getHalfThickness`), and the on-plane distance between the
  ring radii, in a damaging segment. While the axis is vertical (today) the target may therefore sit from 0.05 m below
  to 0.65 m above the attacker in capsule height, so a pair connects in **both** roles only when its two capsules rest
  within 0.05 m of the same height. At rest a capsule hovers 1.06 m above flat ground and 1.1234 m above a point of the
  30° face (the 0.0634 m more is r (1 / cos 30° − 1) for the ground probe's radius r = 0.41 m, `capsuleRadius` 0.42
  less `kProbeShrink`), except within about 0.2 m of a crease, where the probe touches the other face. Measured by
  `BrawlerJoltSlopeCreaseReach.PrintsTheConnectingWindows` (`BrawlerJoltSlopeGoldenTraceTest-rationale.md` §6): a
  flat-side capsule 0.05 and 0.10 m from the concave crease rests 1.0918 and 1.0657 m high, and a slope-side capsule
  0.05 to 0.20 m from the convex crease rests 1.0828 to 1.1216 m above its face point, its probe on the plateau's edge;
  its attack ground sample is then the plateau's up, so after the flip its swing stays horizontal (until task 36: the
  support law v2's estimate takes the slope's face there from its centre probe, so that swing tilts).

  The sweep's windows (each side 0.05 to 1.00 m from the crease in 0.05 m steps, 400 pairs per row; both swing senses
  give the same windows; "after the flip" is task 5's ground-aligned initial conditions on each attacker's own ground
  sample):

  | crease | attacker | today | after the flip | predicted to launch after the flip |
  |---|---|---|---|---|
  | concave | F, slope side | none | all | F's up swing, G 0.15 m or more from the crease |
  | concave | G, flat side | all | all | G's down swing, G 0.15 m or more from the crease |
  | convex | F, slope side | all | F within 0.20 m, or G at 0.05 m | F's up swing, only F 0.25 m or more with G at 0.05 m |
  | convex | G, flat side | F within 0.20 m | F within 0.20 m | G's down swing, F within 0.20 m |

  A launch here is the design's rule (§3.6): the tangent the detector would write leaves the target's movement probe
  face by more than sin 2°.
- **The chosen placement (task 3b).** At the concave crease 2 of the 4 swings connect in both modes at every placement
  (the slope-side attacker never reaches today), and 0.3 m on each side also keeps two predicted launches, so the concave
  pair is unchanged. At the convex crease F moved from 0.3 m to 0.1 m from the edge (`kUpperF`, with the aims
  `kUpperFToG` and `kUpperGToF`); G stays at 0.3 m. Then all 4 convex swings connect in both modes, the most any
  placement gives, and G's down swing at F is predicted to launch after the flip (slot 8). 0.1 m is inside the measured
  0.05 to 0.20 m window with a sweep step on either side; the tightest band margin is G's swing at F, 0.309 m along the
  axis against 0.35 m. The cost: at 0.1 m F's attack ground sample is the plateau's, so the scenario has no tilted
  slope-side swing at the convex crease (that one connects only with G within about 0.05 m of the edge). Since task
  36 the sample there is the slope's face, and F's two convex swings are tilted.

  With 0.3 m at both creases (task 3) four of the eight crease swings landed and none of the convex ones was predicted
  to connect after the flip. From task 3b six landed with the swings built horizontally (`creaseHits=6/8`, as the sweep predicts), and since
  the flip (task 10) all eight land (`creaseHits=8/8`), as it predicted.
- **The capsule test (og-ground-aligned-attacks task 20).** The two bullets above describe the point test the detector
  ran until task 20. Since then a swing connects when the band overlaps the target's movement capsule
  (`RadialHitDetection-rationale.md` §5): on a vertical axis the target's capsule centre may sit from 1.01 m
  below to 1.61 m above the attacker's, and the on-plane reach is 0.48 m to 3.42 m. The sweep then connects every pair
  in every row: each of the sixteen `[GoldenTrace.creaseReach]` lines reads `connecting=400/400`, where the table above
  has none, 96 (F within 0.20 m, or G at 0.05 m) and 80 (F within 0.20 m). Predicted launches after the flip: concave
  as above (360 of 400 for F's up swing and G's down swing), convex F's up swing 320 of 400 (F 0.25 m or more) and
  G's down swing all 400. The scenario's own placement now connects 4 + 4 at the concave crease and 4 + 4 at the convex
  one. The golden scenario itself did not change: all eight crease swings already landed (`creaseHits=8/8`).
- **Stillness is judged horizontally.** A resting capsule's movement velocity flickers between 0 and 0.1633 m/s
  (g·dt) on some ticks, with a vertical position dither of about 3 mm (seen on F and G at the concave crease and on E
  after its hop); the horizontal position does not move. The settle check therefore requires Supported and at most 1 mm
  of horizontal travel per tick.
- **C's overhead in slot 10** is the script's (`InteractionGoldenTraceSlopeScenario-rationale.md` §2).
- **Sampling** is the flat scenario's: every tick through tick 300, every fifth tick after (`isSampleTick`).
