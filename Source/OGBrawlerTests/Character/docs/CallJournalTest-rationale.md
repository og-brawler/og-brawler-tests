<!-- SPDX-License-Identifier: BUSL-1.1 -->
# CallJournalTest — rationale

Sources: `CallJournalTest.cpp` and its recorded data `CallJournal.inl`. Added by task A0b of the og-brawler-feature-separation
initiative (design rev 3, §8 item 9). The instrument is in `JournalingAdapter-rationale.md`.

**Transitional; G2 deletes it.** The journal pins the order of every physics and query call that `SimulatableBrawler` and the
hit detector make, including calls that commute. Swapping the projectile and radial blocks of `SimulatableBrawler::integrate`
changes no State (the goldens and the byte oracle still pass, see §4) but fails this test. While the attack is carved out
of `SimulatableBrawler` (A0 to G2) that strictness is the point: a carve-out that reorders calls is caught at the first tick
where the order changes, before any State drifts. Once the order is free to change, the pin forbids legitimate reorders, so G2
deletes this test, `CallJournal.inl` and the journaling scene.

## 1. What is pinned

The flat and slope golden scenarios run on real Jolt through `callJournal::Scene` (the golden scene on the journaling
adapters), with no nudge and gravity scale 1. Per scenario, `CallJournalTest.cpp` pins the entry count and the final hash:

| Scenario | Ticks | Entries | Final hash |
|---|---|---|---|
| flat | 600 | 21 940 | `0x440AE6B21A283B16` |
| slope | 1480 | 189 359 | `0xE232C52F46EFE79C` |

The hash is FNV-1a 64 over 32-bit words, each fed low byte first (`callJournal::Fnv1a64`). An entry contributes its tick, op,
body, argument count and argument words (`Journal::hashEntry`), so two journals that agree on the hash agree on every call, in
order, with bit-identical arguments.

## 2. Why a hash chain and not the entries

The brief asks for the expected journal to be recorded beside the test, and for a per-tick hash chain instead if both
scenarios together exceed about 5 MB. Written entry by entry, in the style of the goldens' `.inl` files, they take 29 769 470
bytes (the record case writes that file as `CallJournalEntries.inl` and prints its size), so the fallback was taken.

`CallJournal.inl` holds, per scenario, one `{entries, hash}` pair per tick from 0 to the last (`callJournal::tickChain`): the
hash is a running hash that adds the tick number and then that tick's entries, read at the end of the tick, and the count is
that tick's entries. Tick 0 is the scene's construction; it makes no journaled call, so its count is 0. The file is 78 983
bytes. Compile-time checks tie it to the pins in the source: one pin per tick, the last hash equal to the pinned final hash,
and the counts summing to the pinned entry count.

On a mismatch the case prints the first tick whose pair differs, with the expected and actual count and hash, then every
actual entry of that tick (`describe`: floats by value and bits). Because each tick's hash carries every earlier entry, the
first differing tick is the first tick whose calls changed. The expected entries of that tick are not in the tree; the record case regenerates
`CallJournalEntries.inl` from the pre-change code when they are needed.

## 3. The cases

- `CallJournal.FlatGoldenJournalIsPinned` and `CallJournal.SlopeGoldenJournalIsPinned` run one scenario each and compare it
  with `CallJournal.inl` and the pins. They print `[CallJournal.run]` with the entry count and final hash.
- `CallJournal.JournalingSceneStepsAsTheGoldenScene` runs `goldenTraceScene::Scene` and `callJournal::Scene` on both scenarios
  and compares each character's wire bytes on every tick. It checks that the journal describes the goldens' own runs: the
  decorator changes no result.
- `CallJournal.Record` is hidden (`[.CallJournalRecord]`), as the goldens' record cases are. With `OG_GOLDEN_OUT` set it runs
  each scenario twice, requires the two chains to be equal (the journal is deterministic), and writes `CallJournal.inl` and
  `CallJournalEntries.inl` there. `OG_GOLDEN_SOURCE` names the code the file was recorded from. Only `CallJournal.inl` is
  copied into the tree. Since task A0c it also runs the four reference scenes twice each and writes `CallJournalScenes.inl`,
  which is copied into the tree too (§5).

The cases compile only where the target links og-simulation-jolt. Without `CallJournal.inl` the pin cases fail on the empty
chain and the record case still runs, so the file can be recorded from scratch.

## 4. Seen failing (task A0b)

Projectile and radial blocks of `SimulatableBrawler::integrate` swapped: the flat journal first differs at tick 462, the slope
journal at tick 1076; the count is equal (37 and 133) and the hash differs. Tick 462 is `kBlockedProjectileTick`, when B's
first Hadouken spawns its projectile: the first tick with a live projectile, so the first tick on which the projectile block
writes. In the recorded journal B's projectile calls (`setBodyTransform` and `setBodyLinearVelocity` on body 9) come before
B's radial calls (`getBodyTransform` on B's capsule, body 12, and `setBodyTransform` on B's weapon, body 7); after the swap the
radial's come first. The ticks before 462 are equal, because the projectile simulation calls the adapter only for a slot that is
alive or spawning (`BrawlerProjectileSimulation.h`, `snapBody` and `parkBody`). The same swap leaves the flat
and slope goldens in exact mode, the byte oracle and the Jolt fingerprint pin passing: the reorder changes no State.

Guard block moved after the movement block: both journals first differ at tick 1, with equal counts. The guard reads the
capsule's transform and writes its own body every tick, so its calls move in the order from the first step.

## 5. The reference scenes (task A0c)

The two goldens touch the projectile's calls on few ticks, so task A0c pins the journal of its four reference scenes too
(`GoldenTraceReferenceScene-rationale.md`). `JournalingScene.h` names their scenario types (`callJournal::CoreScenario` and its
three siblings), and the same machinery runs them:

| Scene | Ticks | Entries | Final hash |
|---|---|---|---|
| core | 440 | 15 956 | `0xE367AFA5C8FDB65F` |
| radial | 400 | 14 962 | `0x057AD63649F991F3` |
| projectile | 340 | 12 367 | `0x4D45A577602F4913` |
| interaction | 330 | 12 524 | `0xF385B9F8969C64F4` |

The chains are in `CallJournalScenes.inl` (namespace `callJournalSceneData`, 56 625 bytes), a second file so that
`CallJournal.inl` and its pins stay byte-unchanged; the same compile-time checks tie it to the pins. The cases are
`CallJournal.CoreSceneJournalIsPinned`, `CallJournal.RadialSceneJournalIsPinned`, `CallJournal.ProjectileSceneJournalIsPinned`
and `CallJournal.InteractionSceneJournalIsPinned`, and `CallJournal.JournalingSceneStepsAsTheReferenceScenes` checks the
journaling scene's fidelity on the four scenes as §3's fidelity case does on the goldens. The record case records them with
the goldens (§3).

Seen failing (task A0c), the same swap of the projectile and radial blocks: the core and radial journals stay equal (they
spawn no projectile); the projectile scene's first differs at tick 35, its motion-input Hadouken's spawn, and the interaction
scene's at tick 74, the Hadouken right after a swing; counts equal (37 and 37). The four scenes' goldens and the byte oracle
still pass.
