<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `PredictedAttackTest.cpp` — rationale

Source: `Source/OGBrawlerTests/Presentation/PredictedAttackTest.cpp`. The file has no guards document.

It checks og-brawler's `PredictedAttack.h` (`PredictedAttack-rationale.md`): the attack against the real attack machine,
and the tick against hand-built captures, rings and clocks.

| Case | Pins |
|---|---|
| `PredictedAttack.IsTheAttackTheMachineStartsFromIdle` | for 4 aims, 24 move directions and no move, the 4 button combinations and the throw's motion or none (800 inputs): `attackStartedFromIdleBy` equals the sequence a standing character's machine starts on that input. All five answers occur: 0, 1, 4, the throw's sentinel and none |
| `PredictedAttack.ALocalPressIsPendingFromTheLiveSampleUntilItsTickIsSimulated` | with an input delay of 4: a live press on display tick 100 starts on 105 (101 with no delay); a tap captured on tick 101 alone is pending on display ticks 101 to 104 and gone on 105; with a second press captured on 102, the first one is the answer until its tick, then the second |
| `PredictedAttack.ARelayedPressIsPendingUntilItsTickAndNeverLongerThanItsDelayAllows` | pending below its tick and gone from it on; no answer without a tick or without a delay; an input exactly delay + `kMaxRelayLeadTicks` ahead is pending and one tick more is not; a relayed input without a press gives none |
| `PredictedAttack.ReadsTheSourceOfTheCharactersNewestInput` | with live input: the live buttons and triggered action, and a waiting capture before them; without live input, or with no local input at all: the relayed input; no actions or no relayed input give none |
