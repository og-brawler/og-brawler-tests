<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: CallJournalTest.cpp -- a RETIRED file -- retired by og-brawler-feature-separation G2d: the call journal's test, deleted with its recorded chains; named in the record of what was deleted. It must NOT resolve -->
<!-- lint-external-ref: CallJournal.JournalingSceneStepsAsTheGoldenScene -- a RETIRED Catch2 case -- retired by og-brawler-feature-separation G2d with CallJournalTest.cpp; §2 records the fidelity it checked. It must NOT resolve -->
<!-- lint-external-ref: CallJournal.JournalingSceneStepsAsTheReferenceScenes -- a RETIRED Catch2 case -- retired by og-brawler-feature-separation G2d with CallJournalTest.cpp; §2 records the fidelity it checked. It must NOT resolve -->
# JournalingAdapter — rationale

Sources: `JournalingAdapter.h` (the decorator and the journal) and `JournalingScene.h` (the golden scene that runs on it). Neither
file has a guards document: nothing in them needs a `⛔` tag. They were written as the instrument of the call journal of
the og-brawler-feature-separation initiative (task A0b; design rev 3, §8 item 9). Their users today are
`RespawnAttachmentTest.cpp`, which runs the flat golden scenario on `callJournal::Scene` and reads the body writes
from its journal, and `SubSimulationIntegrateTest.cpp`, which wraps its mock adapters in the decorator and compares two
lanes' journals.

**The journal's pins are gone.** The call journal pinned the order of adapter calls, including calls that commute (the
projectile's `integrate` reads no body, so its writes and the radial's could swap with no effect on the simulation). As
a permanent oracle it would forbid legitimate reorders, so og-brawler-feature-separation task G2d deleted it:
`CallJournalTest.cpp` with its recorded chains, `CallJournal.inl` and `CallJournalScenes.inl`. The decorator and the
scene stay for the two users above (the lead's ruling of 2026-12-18 on A26's finding F1).

## 1. The decorator

`callJournal::JournalingPhysicsAdapter` wraps a model of og-simulation's `PhysicsBodyAdapter` concept, and
`callJournal::JournalingQueryAdapter` a model of `SpatialQueryAdapter`. Each forwards every call of its concept to the real
adapter and first appends one entry to a `callJournal::Journal`. `callJournal::JournalingAdapter` holds one journal and both
decorators, so the physics and query calls land in one ordered list.

An entry is `{tick, op, body, args}`:

- **tick:** set by the scene before each step (`Journal::beginTick`). Calls made while the scene is built carry tick 0; the
  golden scenes make none, because registration goes through the real adapters (the factory, `registerShape`,
  `registerVolume`), which are not concept calls.
- **op:** one value of `callJournal::Op` per concept function, plus `setBodyPose`.
- **body:** the `BodyId` of a physics call; the `QueryVolumeId` of `sweep` and `setVolumeParentTransform`; the `ShapeId` of
  `enableShape` and `disableShape`. `overlap` names a list of volumes, so its body is `kNoBody` and the volume ids are its
  arguments.
- **args:** 32-bit words, bit-exact. A float is stored by its bits (`std::bit_cast`), never as formatted text; a matrix column
  by column; a quaternion as x, y, z, w; the volume ids of `overlap` as integers.

Return values are not recorded. The journal pins which calls are made, in which order, with which arguments; what a read
returns feeds the arguments of the writes that follow it, and the State oracles (the goldens, the byte oracle) see the rest.

`setBodyPose` is declared only when the wrapped adapter models `PhysicsBodyPoseWriter`. The executor's restore push picks its
branch with `if constexpr (PhysicsBodyPoseWriter<...>)`, so the decorator has to model exactly what the Jolt adapter models;
`JournalingScene.h` asserts both concepts at compile time. The golden scenes never restore, so no `setBodyPose` entry occurs in
them.

The hit detector holds the physics reader by const reference and reads through `getBodyTransform`, a const function. The
decorators therefore hold the journal by pointer, so a const call can still append.

`describe` prints an entry for a failure message: floats as `%.9g` and their bits, ids as integers.

## 2. The scene

`callJournal::Scene` is `goldenTraceScene::Scene` with the integration executor and the systems executor instantiated on the
decorator types instead of the Jolt adapters (`GoldenTraceScene.h:91-98` is where the golden scene names them: the systems
executor is the composition's `SystemsExec` over a two-alias adapters struct since og-brawler-feature-separation task A10b,
which listed the two detection systems in place of the one hit detector the scene named until then). That is where the decorator has
to go: every physics and query call of a step passes through one of the two, the sub-simulations' calls through the executor,
the executor's own `captureBodyState` calls, and the detection systems' reads and overlaps. Construction, registration, teleports and
the step are copied from the golden scene, in the same order. What it leaves out makes no adapter call: the nudge and the
gravity scale (the journal runs the unnudged scene at scale 1), and the owners' logs and the recorder, which only read state.

Until og-brawler-feature-separation task G2d, `CallJournal.JournalingSceneStepsAsTheGoldenScene` checked that the copy
was faithful: it ran `goldenTraceScene::Scene` and then `callJournal::Scene` on both golden scenarios and compared each
character's State, written with `writeCompositeToSyncedBuffer`, on every tick; the two were equal on every tick of both
scenarios. G2d deleted that check with the journal, so no kept case compares the two scenes: a change to the golden
scene's construction or step that is not copied here leaves `callJournal::Scene` behind without a failing test.

`callJournal::FlatScenario` copies the flat golden's scenario type, which `BrawlerJoltGoldenTraceTest.cpp` keeps in an
anonymous namespace; every value is read from `GoldenTraceScenario.h` and the flat script's header,
`InteractionGoldenTraceScenario.h`, so the copy cannot drift; `RespawnAttachmentTest.cpp` runs it. Until
og-brawler-feature-separation task G2d the header also named the slope scenario and the four reference scenes of task
A0c, aliases the call journal ran (`CallJournal.JournalingSceneStepsAsTheReferenceScenes` checked their fidelity), and
held the byte sink and the State-bytes helper those fidelity checks compared with. G2d deleted them, with the includes
only they needed, by the lead's ruling of 2026-12-18: nothing else used them. `RespawnAttachmentTest.cpp` compiles its
Jolt cases only where the target links og-simulation-jolt, as the golden tests do.
