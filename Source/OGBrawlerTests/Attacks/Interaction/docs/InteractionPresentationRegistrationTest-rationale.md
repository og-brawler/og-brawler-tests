<!-- SPDX-License-Identifier: BUSL-1.1 -->
# InteractionPresentationRegistrationTest — rationale

Source: `InteractionPresentationRegistrationTest.cpp` (og-brawler-feature-separation task A18, 2026-12-08; split
out by task A24b, with the registration cases' file `RadialPresentationRegistrationTest.cpp`).

og-brawler's `Presentation/BrawlerPresentation.h` reports the active attack sequence in its `poseFrameOf`, which
changed in A18; this file pins that it behaves as Unreal's component did before. It reads the radial's initial
conditions over scenes that fire both attacks, so it is an interaction case.

* **The pose's active sequence.** Over the interaction, radial and projectile golden scenes (Jolt, every tick, every
  character), `poseFrameOf` reports the machine's active sequence, and the test compares it with the expression it used
  before A18, the radial initial conditions' `activeAttackSequence`, read from the same state. The two are equal by the
  pairing invariant (`DAttackMachineSimulation-rationale.md` §18). This sweep is the invariant's pin since
  og-brawler-feature-separation task G2d deleted the machine differential, which asserted it on every tick of its closed
  loop. The sweep also requires that the scenes reach real swings and the Hadouken, and that the machine's queued id
  differs from the active one on some tick, so a pose reading the queued id would fail. Seen failing: `poseFrameOf`
  reading `m_queuedAttackSequence`.
