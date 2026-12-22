<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `MoveEdgeTest.cpp` — rationale

Source: `Source/OGBrawlerTests/Presentation/MoveEdgeTest.cpp`. The file has no guards document.

It checks the record's `moveEdge` (og-brawler's `BrawlerPresentationInput-rationale.md` §2 and
`BrawlerPresentation-rationale.md` §7) for a brawler with live input and for a remote one.

**The fixture.** `Client` is one client with two brawlers on og-simulation's own `SimulationInputResolution`: its own, whose
captures come from the live input, and a remote one, whose captures come in through the relay ring before a step, as the
session drains them. `record` builds the frame through `presentationInputOf`'s runtime overload. Its `Entry` stands in for
og-sim-session's `SimulationDisplayEntry`, which this module does not link: `CaptureWindow` copies the two input caches over
64 ticks as that entry's windows do. og-sim-session's `SimulationDisplaySnapshotTest.cpp` checks the real windows against
the caches. The remote brawler's input source exists but has no input component (`bound` is false), as in the Unreal host.
The frame-by-frame case for the remote brawler also reads the record without any source.

**The witness.** `Witness` reads only `intent->moveWorld` and the display tick, frame after frame, and remembers the tick on
which the move went to or from zero. It does not know about captures or arrivals, so the two frame-by-frame cases compare
the field with what the frames showed. The scripted moves hold a press, a change to a diagonal, a release after it, a tap of
one tick, a second press, a change of direction and a second release: six edges.

**One step per frame.** The frame-by-frame cases draw a frame after every step, and before the step that captures its live
input, as the Unreal host does. `BrawlerPresentationInput-rationale.md` §2 lists how `atTick` can differ from the tick a
change was first drawn on when a frame runs several steps, or when a host steps before it draws. No case here covers those.

| Case | Pins |
|---|---|
| `MoveEdge.TheOwnBrawlersEdgeIsTheTickItsLiveMoveFirstShowedOnEveryFrame` | on every frame from tick 100 to 184 the edge is the witness's, also when the same frame is presented again: the press on 109, whose capture is 110; the release after the diagonal on 129, with a stall on that tick; and a press on 148 that the skip to 150 captures |
| `MoveEdge.ARemoteBrawlersEdgeIsTheTickItsRelayedMoveFirstShowedOnEveryFrame` | the same for relayed captures that arrive nine and three ticks after they were taken, on their own tick, and two ticks ahead of this client's clock; and the edge is the same without an input source |
| `MoveEdge.AChangeBetweenTwoMovesIsNoEdgeButIsTheLastMove` | for both brawlers: a change from right to the diagonal keeps `atTick` and replaces `lastMoveWorld`, and the release keeps the diagonal |
| `MoveEdge.AHistoryWithoutAChangeHasNoEdge` | for both brawlers: no captures at all, no move for 81 ticks and one move held for 81 ticks give no edge; a release is gone once the last capture before it leaves the 64-tick window |
| `MoveEdge.AResimulationLeavesTheFramesEdgeAsItWas` | for both brawlers, on every tick from 112: after the inputs of the last eleven ticks are collected again for a resimulation, the same display tick has the same edge |
| `MoveEdge.ALateOrRepeatedCaptureCountsFromTheFrameThatFirstShowedTheMove` | the capture that starts the move arrives eight ticks after it was taken: the edge is the tick it arrived for; it arrives twice: the first one counts; it arrives after a newer one that already showed the move: the newer one's tick stays, also when the capture between the two is lost; the last move before a release arrives after the release: `atTick` stays and `lastMoveWorld` becomes that move |
| `MoveEdge.ACaptureWithoutAUsableArrivalIsDatedByTheTickItApplies` | on hand-filled rings: without an arrival the edge is capture + delay, held at the display tick, and there is none while no delay is known; an arrival stamped with the display tick itself is held at it; an arrival stamped above the display tick is not used |
| `MoveEdge.AStickInsideItsDeadZoneIsNoMove` | a stick just inside the move dead zone gives a move of exactly (0, 0), and one just outside it a unit direction |
