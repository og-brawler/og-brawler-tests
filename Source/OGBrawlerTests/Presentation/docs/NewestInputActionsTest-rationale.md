<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `NewestInputActionsTest.cpp` — rationale

Source: `Source/OGBrawlerTests/Presentation/NewestInputActionsTest.cpp`. The file has no guards document.

It checks og-brawler's `NewestInputActions.h` (`NewestInputActions-rationale.md` there): which buttons and which action the
presentation's record carries, and the tick it says the simulation will take them. The two tick cases compare with
og-simulation's own `SimulationInputResolution`, the class that serves the inputs, so a change of the schedule there fails
here. Each input carries its capture tick in its move direction, which tells which capture a tick was served.

| Case | Pins |
|---|---|
| `NewestInputActions.TheRelayedTickIsTheTickTheSimulationServesThatInputOn` | captures relayed two ticks after they were taken, with a stamped delay of 6 and from tick 130 of 4: from the second tick on the answer is capture + delay, and the scheduled read on that tick serves that capture. The first tick has no answer: the arrival is noted only once the character has been read. Not compared: captures the change of delay overtakes, which the read refuses |
| `NewestInputActions.TheRelayedTickTakesTheNewestCaptureAndTheNewestScheduledRead` | on hand-filled rings: no answer without an arrival or without a read that formed a probe; the highest capture tick wins, across the ring's wrap; the delay is that of the read with the highest tick, and a read that formed no probe is passed over |
| `NewestInputActions.TheLiveTickIsTheTickTheDelayLineServesTheNextCaptureOn` | for input delays 0, 1 and 5: after each tick the answer is a tick on which the delay line serves the next tick's capture |
| `NewestInputActions.ARemoteCharactersActionsAreItsRelayedInputs` | the relayed buttons and action, not the input collection's; no tick without the rings; nothing while nothing is relayed |
| `NewestInputActions.TheLocalCharactersActionsAreItsLiveButtonsAndTheMatchTheNextTickWouldMake` | the live buttons, not the relayed ones and not the visualization input's; with back held for 40 ticks, a right press answers the projectile motion's action, and the same button held in the last capture answers none; an input type without buttons gives nothing |
