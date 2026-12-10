<!-- SPDX-License-Identifier: BUSL-1.1 -->
# RadialPresentationRegistrationTest — rationale

Source: `RadialPresentationRegistrationTest.cpp` (og-brawler-feature-separation task A18, 2026-12-08; split out
by task A24b, with the pose case's file `InteractionPresentationRegistrationTest.cpp`).

og-brawler's `Presentation/BrawlerPresentation.h` registers the visualization's query volume for a host
(`brawlerPresentation::registerVizVolumes`), which forwards to the radial's `brawlerRadial::registerVizVolumes`. It
moved in A18; this file pins that it behaves as Unreal's component did before.

* **Registration, with a retry.** A counting registrar answers `std::nullopt` once, then an id. The first call returns
  `false` and leaves the three states (`target`, `aim`, `blockPrediction`) empty: Unreal answers `Retry` there and the
  states are only ever built over a registered volume. The second call returns `true`, with one successful
  registration, and the target and block-prediction states hold that one id. A third call registers nothing and keeps
  the id: registration is idempotent, so a host that calls it again cannot register the volume twice. Seen failing:
  the "already registered" test dropped, which registers a second volume on the third call.
* **The descriptor.** The registrar receives the descriptor Unreal built: a sphere of twice the attack circle's outer
  radius, `collisionCategory::bodyAndGuard` as the search categories, the identity offset and
  `collisionCategory::queryRouting` as the trace category.
