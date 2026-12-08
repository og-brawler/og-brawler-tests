<!-- SPDX-License-Identifier: BUSL-1.1 -->
# PresentationRegistrationTest — rationale

Source: `Source/OGBrawlerTests/PresentationRegistrationTest.cpp` (og-brawler-feature-separation task A18, 2026-12-08).

og-brawler's `Presentation/BrawlerPresentation.h` registers the visualization's query volume for a host
(`brawlerPresentation::registerVizVolumes`), and its `poseFrameOf` reports the active attack sequence. Both moved or
changed in A18; this file pins that they behave as Unreal's component did before.

* **Registration, with a retry.** A counting registrar answers `std::nullopt` once, then an id. The first call returns
  `false` and leaves the three states (`target`, `aim`, `blockPrediction`) empty: Unreal answers `Retry` there and the
  states are only ever built over a registered volume. The second call returns `true`, with one successful
  registration, and the target and block-prediction states hold that one id. A third call registers nothing and keeps
  the id: registration is idempotent, so a host that calls it again cannot register the volume twice. Seen failing:
  the "already registered" test dropped, which registers a second volume on the third call.
* **The descriptor.** The registrar receives the descriptor Unreal built: a sphere of twice the attack circle's outer
  radius, `collisionCategory::bodyAndGuard` as the search categories, the identity offset and
  `collisionCategory::queryRouting` as the trace category.
* **The pose's active sequence.** Over the interaction, radial and projectile golden scenes (Jolt, every tick, every
  character), `poseFrameOf` reports the machine's active sequence, and the test compares it with the expression it used
  before A18, the radial initial conditions' `activeAttackSequence`, read from the same state. The two are equal by the
  pairing invariant that `MachineDifferentialTest.cpp` asserts on every tick of its closed loop. The sweep also requires
  that the scenes reach real swings and the Hadouken, and that the machine's queued id differs from the active one on
  some tick, so a pose reading the queued id would fail. Seen failing: `poseFrameOf` reading `m_queuedAttackSequence`.
