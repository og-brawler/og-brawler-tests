<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: BrawlerJoltGoldenTrace.MatchesTheRecordedTrace -- a RETIRED Catch2 case -- og-brawler-feature-separation task A25b split it by owner into MatchesTheRecordedCoreTrace, …RadialTrace and …ProjectileTrace; §3 records task 3's run of it -->
<!-- lint-external-ref: SupportLawScorecardTest.cpp -- a RETIRED file -- og-brawler-feature-separation task A25c split it by case into RadialSupportLawScorecardTest.cpp and InteractionSupportLawScorecardTest.cpp; §1 records what it did until og-ground-aligned-attacks task 37 -->
# GoldenTraceScene — rationale

Source: `GoldenTraceScene.h`. This file has no guards document: nothing in it needs a `⛔` tag. It holds the
headless brawler-on-Jolt harness that every golden trace runs: the flat one (`BrawlerJoltGoldenTraceTest.cpp`,
scenario `GoldenTraceScenario.h`, its script `InteractionGoldenTraceScenario.h`), the slope one
(`BrawlerJoltSlopeGoldenTraceTest.cpp`, scenario `GoldenTraceSlopeScenario.h`, its script
`InteractionGoldenTraceSlopeScenario.h`) and the four reference scenes (`GoldenTraceReferenceScene-rationale.md`).
The trace format, the metrics and the envelope are in `GoldenTraceFormat-rationale.md`. Which fields a sample holds is
decided by the field owners the scene is given (§6).

The harness was moved here from `BrawlerJoltGoldenTraceTest.cpp` by og-ground-aligned-attacks task 3, so that a second
scenario could run through the same code. The flat golden's two `.inl` files and its field names did not change, and the
flat golden still passes in exact mode (§3).

## 1. What a scenario provides

`goldenTraceScene::Scene` is a template on a scenario type, checked by the `goldenTraceScene::Scenario` concept. The
type is a struct of static members, because a template parameter cannot name a namespace:

| member | what the scene does with it |
|---|---|
| `kGenerator` | the generator name of a live run's header (`viewOf`); a recorded golden's header names its record case |
| `kDtSeconds`, `kScenarioTicks` | the tick length and the number of ticks a run steps |
| `isSampleTick` | which ticks after tick 0 are recorded |
| `statics` | the queryable static world (the arena) |
| `staticData` | the brawler static data, given a gravity scale |
| `inputAt` | each character's input on each tick |
| `characters` | the character list: id, body slot, field-name prefix, spawn point |
| `spawnTable` | the ring-out spawn points the scene writes into the static data |
| `teleports` | scripted teleports: character, tick, target point (§4) |

Each golden scene's scenario names in `kGenerator` its scene's single record case, `<Scene>GoldenTrace.Record`, which
task A25b retired when it split each scene's recording into one `Record<Owner>` case per owner (§7). A recorded
golden's header does not take that name: `recordGoldenAndEnvelope` writes the name of the Catch2 case that runs it
(`Catch::getResultCapture().getCurrentTestName()`), so each per-owner file names its own record case, for example
`BrawlerJoltRadialGoldenTrace.RecordRadial`, or `BrawlerJoltCoreSceneRadialGoldenTrace.RecordRadial` for the core
scene's radial trace. Until og-brawler-feature-separation task G2d the writer took `kGenerator`, and the per-owner files
kept the scene's name on purpose: A25b's union check required each stored trace's header to equal the scene's unsplit
trace's, generator included, and the unsplit files were written under that name. G2d deleted the check and the unsplit
traces and re-ran the 16 record cases; only each golden's generator line changed (§7).

**An optional member, `configureStaticData`** (since og-ground-aligned-attacks task 33). `simulatableBrawler::StaticData`
can be neither copied nor moved, so a scenario cannot change one field of the value `staticData` returns. When the
scenario declares `static void configureStaticData(simulatableBrawler::StaticData&)`, the scene calls it first in its
constructor body, before it registers any character, so a field it sets reaches every character's query volumes. The
support-law rigs set `m_movementStaticData.supportLaw` with it (`SupportLawScorecardTest.cpp`, `PlatformEdgeTest.cpp`,
`SupportEstimateTest.cpp`) until og-ground-aligned-attacks task 37 deleted that switch with the Legacy law; since then
no scenario declares the member, and the scene keeps the hook for the next field that needs it. The Jolt world has
already read the gravity by then, so the member must not change it. The concept does not require the member.

The flat test's `FlatScenario` forwards each member to `goldenTraceScenario` (its two characters A and B, its spawn
table of slot 0 at `kSpawnA` and slot 1 at `kRespawnB`, and no teleports). The slope scenario is
`goldenTraceSlopeScenario::Scenario`, with the slope script (`InteractionGoldenTraceSlopeScenario-rationale.md`). A
`static_assert` beside each one checks the concept.

## 2. The harness

The `Scene` runs the brawler the way an inline Jolt authority does, with no UE in the loop:

- **World.** The slot template is `joltTickWorldHost::slotTemplateOf` of `SimulatableBrawler`, the world
  config is `joltTickWorldHost::stepWorldConfigOf` (ring depth 0, as on the authority) and the statics are
  built with `joltTickWorldHost::buildStatics`: the three calls `JoltTickWorldHost::build` makes. Gravity is
  the movement StaticData's `gravity` along the frame's up (`simFrame::withHeight`), which in the simulation's
  frame (+Y up) is `(0, g, 0)`, the vector the UE backend gives the Jolt world. No brawler body takes that gravity: each one's
  `BodyDescriptor` has `enableGravity` false, so Jolt gives it a gravity factor of 0, and a wrong world
  gravity does not change the trace (measured: with the literal `(0, 0, g)` in its place at Y-up, the
  bounds comparison prints the same maxima, to every printed digit, as with the correct value). The gravity the trace sees is the movement simulation's own, applied
  along its up axis.
- **Adapters.** `JoltPhysicsBodyAdapter` and `JoltSpatialQueryAdapter` over that world, with the six
  collision categories the brawler maps. A `JoltWorldAccessScope` stands in for the world lock, as in the
  og-simulation-tests Jolt rigs.
- **Registration.** `Scene::registerCharacter` is `JoltTickWorldHost::bind` (one `JoltPhysicsFactory` per
  character, each declaration's body, shapes and query volumes) followed by the brawler roster's
  `BrawlerRosterUImpl::onBodiesCreated` (the capsule binding, the spawn teleport, the ring-out spawn slot),
  then the store, the systems' registration hook and the body-slot occupancy, in the order
  `UESimulationSession::tryRegister` runs them. Characters register in the order of the scenario's character list.
- **Static data.** `simulatableBrawler::StaticData` from the scenario's `staticData`. The ring-out spawn points named by
  the scenario's `spawnTable` are then set, as the roster seeds the spawn table from the level. Nothing else in the
  static data is overridden.
- **The step.** One authority tick is `SimulationManager`'s authority step followed by the step driver's
  physics step: `firePreIntegrate`, `integrateAll`, `firePostIntegrate`, `JoltWorld::step`,
  `captureBodyStatesAll`. Before them, `Scene::applyTeleports` writes the tick's scripted teleports (§4). The systems
  are the game's three (hit detection, hit routing, ring-out score) in the game's order; a `static_assert` checks
  detection fires before routing. Every character's input is taken from the scenario's `inputAt`, in character-list
  order. The tick dt is the scenario's `kDtSeconds`; both scenarios use the project's `AsyncFixedTimeStepSize`
  (0.016667 s).

The harness reads state only after `captureBodyStatesAll`, from the storage, so a sample is what the
authority would publish for that tick. One exception: the hit detector's outputs (the radial's
`getHitsThisTick` and `getGuardBlockedThisTick`, the projectile's `detectedThisTick`) are consumed and cleared
inside the same tick, so they read empty after the step. `Scene::noteOwners` reads them between
`firePreIntegrate` and `integrateAll`, after routing has used them: for each character, it calls the `note` of every
owner that keeps a per-character log, in the order the owners are named, and each `note` keeps cumulative counts with
the last tick and target in its owner's log (§6). It only reads, so the run is unchanged. Cumulative counts also
survive the sparse sampling, where a one-tick event would otherwise fall between samples.

`Scene::record` writes one sample: for every character, in character-list order, each field owner's `record`, in the
order the owners are named (§6), each field name starting with the character's prefix.

## 3. The flat golden is unchanged by the move

The flat run performs the same calls in the same order as before the move: spawn points for slots 0 and 1, then
registration of A and B, then per tick the inputs of A then B, the detections of A then B, and the records of A then
B. The scripted teleports are an empty list for it. Measured at task 3: `BrawlerJoltGoldenTrace.MatchesTheRecordedTrace`
passes in exact mode against the unchanged `.inl` files (361 samples, 120 fields, 0 mismatching), with the
`[GoldenTrace.signedZero]` line all zero, and `BrawlerJoltGoldenTrace.ScenarioCoversEveryScriptedMechanic` prints the
coverage counts `GoldenTraceScenario-rationale.md` §5 records.

## 4. Scripted teleports

A `goldenTraceScene::Teleport` moves one character at the start of one tick. `Scene::applyTeleports` sets the
character's movement initial conditions, `teleportPending` and `teleportPos`, exactly as registration seeds the spawn
point; the movement simulation consumes them in that tick's integrate (it places the capsule, zeroes the velocity and
clears the command flag), the same path the ring-out respawn takes. It is a cut in a test script, not a game
mechanic: it lets one scenario reuse two characters at several places (the slope's crease pairs) within its tick
budget. Nothing else in the state is touched, so a teleport is scheduled only for a character that is idle (not
attacking, not in a hit lockout).

## 5. Runs, nudges and the shared cases

`goldenTraceScene::runScenario` builds a scene with the owners it is given (§6), records tick 0, steps every tick and
records the sample ticks.
`goldenTraceScene::envelopeNudges` lists the envelope runs: for each character in list order, spawn component 0 then 1,
one ULP up then down. For the flat scenario that is the same eight nudges, in the same order, as the hand-written list
it replaced (the order the flat envelope's `kEnvelopeNudges` records).

The two cases every golden needs are shared:

- `goldenTraceScene::requireMatchesTheRecordedTrace` is the body of a `MatchesTheRecorded<Owner>Trace` case: the mode from
  `OG_GOLDEN_MODE`, the header checks, the comparison and its printed lines
  (`BrawlerJoltGoldenTraceTest-rationale.md` §2).
- `goldenTraceScene::recordGoldenAndEnvelope` is the body of a `Record<Owner>` case: it runs the base scenario twice and
  requires the runs to agree bit for bit, runs the nudges, and writes the golden and the envelope under the given file
  names into `OG_GOLDEN_OUT` (`BrawlerJoltGoldenTraceTest-rationale.md` §3). Its third parameter is the docs pointer
  line both files carry, `goldenTrace::kFormatDocsPointerLine` by default (`GoldenTraceFormat-rationale.md` §3); a
  test outside `GoldenTrace/` passes the path from its own folder. It returns the base trace.

## 6. Field owners

**Provenance.** og-brawler-feature-separation task A25a (2026-12-10), the recorder split by owner. Until then the scene
recorded every field itself, in one member function; A25a kept that body as an unsplit owner for the six golden
tests, and task A25b retired it when each scene's stored trace was split by owner (§7).

`goldenTraceScene::Scene` takes, after its scenario, a list of field owners: `Scene<ScenarioT, Owners...>`. An owner is
a type with `template <class SceneT> static void record(const SceneT& scene, goldenTrace::Recorder& recorder, const
std::string& prefix, unsigned int id)`; `goldenTraceScene::FieldOwner` is that requirement, and a `static_assert` in
`Scene::record` states it in its message. For each character, `Scene::record` calls every owner's `record` in the
order the owners are named, with the character's prefix and id. An owner reads the scene through `scene`: the storage,
the systems (the ring-out score) and the owner's own per-character log (below).

**An owner may keep a per-character log** (og-brawler-feature-separation task A25c, 2026-12-10). An owner that
declares a type `Log` also declares `template <class SceneT> static void note(const SceneT& scene, Log& log, unsigned
int id, uint32_t tick)`; `FieldOwner` requires the pair, and the `static_assert`s in `Scene::record` and
`Scene::noteOwners` state it in their messages. The scene keeps one `Log` per character for each such owner it is
given, created when it registers the character, and calls `note` each tick where §2 says. A reader takes one with
`scene.template logOf<OwnerT>(id)`, which refuses, each by a `static_assert` that says why, an owner the scene was not
given and an owner that declares no `Log`. Its return type is deduced, so an owner without a `Log` reaches the second
assert; until og-brawler-feature-separation task G2d the signature named `OwnerT::Log` and such a call failed overload
resolution with no message (C2672). The radial's log counts its melee hits and guard blocks, the projectile's its hits
and guard blocks; each `note` is the part of the scene's own note function that read its feature's detector outputs,
moved unchanged. The core keeps no log, and a scene given no owner with a log notes nothing. The reference scenes'
helper builds its scene with both attacks' owners and reads both logs, as the slope test does; the platform-edge rig
reads the radial's.

**A scene with no owner records nothing.** `Scene<ScenarioT>` still compiles, so the tests that step a scene and read
its state without recording build it that way. A recording call cannot: `Scene::record`, `runScenario`,
`requireMatchesTheRecordedTrace` and `recordGoldenAndEnvelope` each refuse an empty owner list with a `static_assert`.

**A body is named by its declaration.** `goldenTraceScene::recordBodiesOf<SubSimulationT>` records each body that the
sub-simulation's `PhysicsDeclarations` list declares, in list order, as `<prefix>body.<name>.position`, `.rotation`,
`.linearVelocity` and `.angularVelocity`, where `<name>` is the declaration's `name` (each body's name is unique in the
composite). The value is the declaration's `bodyStateOf`, read from the state, with the same tags as the unsplit
owner's bodies.
The name carries no index in the composite, so it does not change when a feature's bodies leave the composite.

The owners today:

| owner | file | its fields |
|---|---|---|
| `goldenTraceCore::CoreGoldenFields` | `CoreGoldenFields.h` | the core's (`CoreGoldenFields-rationale.md`) |
| `radialGolden::RadialGoldenFields` | `Attacks/Radial/RadialGoldenFields.h` | the radial's |
| `projectileGolden::ProjectileGoldenFields` | `Attacks/Projectile/ProjectileGoldenFields.h` | the projectile's |

The three owners together record the fields of the unsplit traces task A0c stored, under the body-name mapping; task
A25b's union check proved it for every scene from the stored traces, until og-brawler-feature-separation task G2d
deleted the check with the unsplit traces.

## 7. One stored trace per owner

**Provenance.** og-brawler-feature-separation task A25b (2026-12-10), by the lead's ruling 1.

Each golden scene stores one trace, a golden and its envelope, per owner it stores. A trace's files are named by the
unsplit file's name up to its golden suffix, then the owner: `BrawlerJoltRadialGoldenCore.inl` and
`BrawlerJoltRadialGoldenCoreEnvelope.inl` are the radial scene's core trace. Two rules place them:

- a scene stores the trace of every owner with a field that moves in the scene's unsplit trace;
- a trace and its test live in the folder named by the features of the scene's script and of the trace's owner
  together: `GoldenTrace/` for none, `Attacks/Radial/` or `Attacks/Projectile/` for one, `Attacks/Interaction/` for both.

| scene | stored owners | where |
|---|---|---|
| core | core; radial | `GoldenTrace/`; `Attacks/Radial/` |
| radial | core, radial | `Attacks/Radial/` |
| projectile | core, projectile; radial | `Attacks/Projectile/`; `Attacks/Interaction/` |
| interaction, flat, slope | core, radial, projectile | `Attacks/Interaction/` |

That is 16 traces. The core and radial scenes store no projectile trace: every projectile field holds one value through
them, which A25b's union check proved from the stored data. The unsplit traces stayed in `GoldenTrace/` for that check
only, until og-brawler-feature-separation task G2d deleted both. G2d re-ran the 16 record cases so that each golden's
header names its own record case (§1); every other byte of the 32 files is A25b's.
