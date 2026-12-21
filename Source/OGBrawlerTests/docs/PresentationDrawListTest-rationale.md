<!-- SPDX-License-Identifier: BUSL-1.1 -->
# PresentationDrawListTest — rationale

Source: `Source/OGBrawlerTests/PresentationDrawListTest.cpp`. The golden-data test of research R2 §6.2, items 1–4, for
og-brawler's `Presentation/VizDrawList.h` and `Presentation/BrawlerPresentation.h` (og-brawler-bevy task 35, 2026-12-01).
What the code under test does is in og-brawler's `VizDrawList-rationale.md` and `BrawlerPresentation-rationale.md`.

## 1. The scenarios

117 brawler states, each run through `brawlerPresentation::visualizeBrawler` with a fake session (the concept of
`BrawlerPresentation-rationale.md` §2) and the shipped `simulatableBrawler::StaticData`:

* **55 flat cases**, the grid of `GroundAlignedVisualizationTest.cpp`'s 55 (five aims × three move directions × idle aim, swing,
  block prediction; five aims × legacy arcs idle and attacking), each now a whole-pass state: the idle-aim cases turn the
  movement debug pass on, the swing cases carry a guard hit (a timed sphere), the block cases a defender, a live projectile
  and a block sphere, and the legacy-arc cases are remote characters drawn from a relayed input with the arcs on.
* **55 slope cases**, the same grid on a 30° slope (the guard posed on the slope, the swing's frame tilted).
* **7 render-rate echo states** from `RenderRateInputEchoTest.cpp`: a local character over four render frames of one sim
  tick, a remote with a held relayed input, a remote with nothing relayed, and a character with no input collection.

## 2. The cases

* **Transcription** (R2 item 1). A recording renderer writes each seam call as words, together with the colour Unreal
  draws it in (`vizPalette`, with the mesh alpha) and, for an arc, ten lines from an independent copy of the sweep. The
  draw list of the same pass, decoded, must give the same words. Seen failing: a triangle stored with the mesh alpha; a
  mesh stored with the default alpha; an arc stored with nine segments.
* **Pre-move sequence.** `preMoveSequence` began as the body of Unreal's `TickComponent` at commit e125dc6 from the
  display-state lookup to the end of the block-prediction pass (lines 293-424), with the component's members as
  parameters. og-brawler-feature-separation task A27 put it in the grouped order (§3) and gave it one renderer per group;
  the case passes the same recording renderer three times. The pass must make the same calls, word for word, in all 117.
  Its aim follows the pass's: since 2026-12-21 a character without live input aims along its relayed input (§4).
* **The groups against A18** (task A27, §3). `TheCoreGroupIsA18sCoreCalls` here, `RadialDrawPinsTest.cpp` and
  `ProjectileDrawPinsTest.cpp` require each group's run of the pass's list to be, call for call and bit for bit, that
  group's calls in the list recorded before A27. `TheGroupedListDrawsEveryA18CallOnce` requires the same number of calls
  and the same multiset of calls.
* **Replay.** `vizDrawList::replay` into the recording renderer gives the recorded calls back.
* **Pinned hashes** (R2 item 2). FNV-1a over every buffer of the draw list, per scenario, in the printed-table pattern of
  `GroundAlignedVisualizationTest.cpp` (the case prints the table; a changed row is copied in only after the change is
  understood). og-brawler-feature-separation task A27 re-pinned 116 of the 117 rows on purpose, for the grouped order
  (§3); the one it kept, `echo.remote/none`, draws nothing. The command counts did not change. The hashes depend on the visualizations' own float arithmetic, which uses the platform's trigonometry
  through glm, so they are pinned for the platform that runs this module; the list's own arc samples use `simTrig`.
* **Allocation** (R2 item 3). Counting allocators on the list and the timed spheres over a 120-frame scripted swing:
  nothing after construction. Under Unreal the case also wraps the engine allocator for the same frames
  (`EngineAllocationScope`, the calling thread only, with a control allocation that must be counted) and prints the
  visualization side's count; replacing the global `operator new` is not possible there. Seen failing: `shrink_to_fit`
  in `clear()`.
* **Timed spheres** (R2 item 4): ⌈lifetime / dt⌉ frames for seven lifetime and step pairs, and de-duplication across
  frames and owners. Seen failing: no de-duplication; the expiry compared below zero.
* **Capacities**: the peaks over the scenarios and over eight brawlers, printed and checked against the header's
  capacities; a full list refuses whole commands and counts them.
* **Timing** (hidden, `[PresentationDrawListTiming]`, not in `[@og]`): eight brawlers, the pass with a do-nothing
  renderer, with the list, and the replay; median and p99 per frame. A kept measurement: run it only on a quiet host.

## 3. The grouped order and A18's list

*The 14 rows of §4 are no longer A18's; every other row is.*

og-brawler-feature-separation task A27 grouped the pass's draws by feature: the radial's, then the projectile's, then
the core's (`BrawlerPresentation-rationale.md` §3). That changes the order of the list and nothing else, and these cases
prove it against the list of the code before the change (that initiative's task A18).

**A18's list is data.** It was recorded from A18's committed code, before any A27 edit, by a scratch test that ran A18's
`visualizeBrawler` and, separately, each of its call sites in A18's order, each into its own recording; the
concatenation equalled A18's list call for call in all 117 scenarios. Each call got its site's group:
* the swing, the targets and the block prediction: the radial;
* the projectile: the projectile;
* the movement debug pass: the core;
* the aim: its **first** call is the core's (the aim line, which the aim indicator always draws first), its **last** call
  is the core's when the move stick's length is above 0.0001 (the move-direction line, drawn last and only then), and
  every other call is the radial's. Those are the two draws A27 moved to the core (`AimArrowVisualization.h`); the rule
  follows `dAttackAimVisualization::detail::drawAimIndicator`'s order before A27.

Per scenario, the tables hold each group's call count and an FNV-1a hash over its calls in order (each call's op, word
count and words), and a hash of the sorted per-call hashes of the whole list (the multiset). The core's rows and the
multiset are here (`kA18ListPins`), the radial's in `RadialDrawPinsTest.cpp`, the projectile's in
`ProjectileDrawPinsTest.cpp`.

**Where the groups are cut.** `presentationDrawListGroups::groupsOfEveryScenario` (declared in
`PresentationDrawListGroups.h`) runs the pass and `preMoveSequence` with one recording per group, and cuts the pass's
list after the radial's and the projectile's counts. `concatenationHolds` says the three recordings, concatenated, are the
pass's list, so the cut is exact; the core case checks it.

**Seen failing** (A27): one arc of the aim circle dropped fails the radial case only, on every scenario with a visualization
input; the arrow drawn outside the indicator frame fails the core case only, on the slope scenarios. Both also fail the
multiset case, which sees every call.

## 4. The rows re-recorded for a remote's relayed aim

Since 2026-12-21 the target pass of a character without live input draws toward the aim of its newest relayed input, not
toward `simFrame::kForward` (`BrawlerPresentation-rationale.md` §6 in og-brawler). The legacy-arc scenarios are the ones
with such a character and the arcs on. 14 of their 20 rows changed, in the hash table, in `kA18ListPins` (13 rows; the
multiset of `slope30/legacyArcs.attacking/300` did not change) and in `RadialDrawPinsTest.cpp`:

* **Aims 90 and 200, idle and attacking, flat and on the slope** (8 rows): both defenders stand 8° and 35° from the aim,
  and were outside the arcs' angle of `kForward`. Their arcs are drawn now, so the counts grew: 18 to 28 (idle) and 18 to 26
  (attacking) on the flat ground, 45 to 91 and 45 to 89 on the slope.
* **Aims 37 (idle) and 300 (idle and attacking)** (6 rows): the defenders were inside the angle before and still are, so the
  counts are the same; which part of the arc is filled and which side it opens to follow the new aim.
* **Aim 0, and attacking at 37:** unchanged. There the two aims draw the same arcs.

The core's rows, the projectile's rows and every scenario with live input kept their recorded values.
