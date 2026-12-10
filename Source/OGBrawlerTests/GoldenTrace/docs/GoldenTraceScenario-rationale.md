<!-- SPDX-License-Identifier: BUSL-1.1 -->
# GoldenTraceScenario — rationale

Source: `GoldenTraceScenario.h`. This file has no guards document: nothing in the header needs a `⛔`
tag. The harness that runs the scenario is described in `BrawlerJoltGoldenTraceTest-rationale.md`.
The scene's script (its tick constants, `kInputScript`, and `scriptRowAt` and `inputAt`, which read it) moved to
`InteractionGoldenTraceScenario.h` (`InteractionGoldenTraceScenario-rationale.md`) at og-brawler-feature-separation
task A25c (2026-12-10): it scripts both attacks. §3 to §5 point to where their script parts went.

## 1. Native literals

Every length, point, direction and rotation in the scenario is a native literal: metres, og axes (+Y up,
forward −Z, right +X). Through the two flips (og-sim-metres-yup tasks 17 and 19) the scenario was written
in the legacy numbers (UE centimetres, Z up, x forward, y right) and passed through `simFrame`'s legacy
wrappers (deleted at task 24), so it meant the same world in every frame and unit the two knobs could select. Task 22 replaced each wrapped value by the
float the wrapper returned at (metres, Y up), measured bit for bit in the real build (a probe of every
static shape, spawn point, scripted input and static-data value before and after the rewrite: all equal).
So the golden recorded by task 19 still passes in exact mode.

- **Points and boxes** (`kSpawnA`, `kSpawnB`, `kRespawnB`, `kFloorCentre`/`kFloorHalfExtents`,
  `kRampCentre`/`kRampHalfExtents`, `kPlateauCentre`/`kPlateauHalfExtents`) are `glm::vec3` literals. The
  ramp's and the plateau's were derived, in centimetres, from the ramp angle and the step height: the run
  is `kStepHeight / tan(kRampAngleDeg)`, the half length is half the run over `cos(kRampAngleDeg)`, the
  centre is the top face's midpoint moved 0.1 m (the slab's half thickness) along the face normal, and the
  plateau spans the ramp's top (`kRampTop`) to `kStepEdge`. The literals are that derivation's floats, so
  they carry its rounding (for example `kRampTop` is `21.324244f`, not the exact 21.3242432…).
- **The ramp's rotation** is still computed: `glm::quat(cos(a/2), sin(a/2), -0, 0)` for the ramp angle `a`,
  a turn about the right axis (+X). It is the wrapped quaternion of the legacy rotation about −y written
  with `cos(a/2)` and `sin(a/2)` for `cos(−a/2)` and `−sin(−a/2)`; the probe shows the same matrix bits.
- **The aim and move directions** (`kTowardB`, `kTowardA`, `kAlongTheArena`, `kBackAlongTheArena`, `kStill`,
  `kGuardBlocksRightSwing`, `kGuardBlocksLeftSwing`) keep the `-0` components the wrapper's negation of a
  `+0` forward component produced.
- **The static data** (`scenarioStaticData`) takes walk speed `kMaxWalkSpeed` (1 m/s), step speed
  `kStepSpeed` (1 m/s) and gravity `kGravity` (−9.8 m/s²); the step period `kStepPeriodTicks` is a tick
  count. The stick (`moveStick`) is input space. The world's gravity is that static data's gravity along
  the frame's up.

The trace is still compared in the legacy (canonical) frame: the recorder converts every value back
(`GoldenTraceFormat-rationale.md`).

`scenarioStaticData` passes the five arguments of the `simulatableBrawler::StaticData` constructor: the
movement model (`kMovementModel`) and the four values above. Besides these, the harness overrides only
the ring-out spawn points of slots 0 and 1: the test's `Scene` constructor sets them to the scenario's
`kSpawnA` and `kRespawnB`. Everything else in the static data keeps the game's defaults, for example the
ring-out kill plane, `brawlerRingout::StaticData::killPlaneHeight` (−5 m), authored where it is defined
(`BrawlerRingoutSimulation.h`).

## 2. The arena

All of it sits about 20 m forward of the world origin (z ≈ −20), away from where the unused slot bodies
sit (the parked slots, and the projectile bodies of a character that has not fired). "Forward" below is
the distance along −Z.

- **Floor:** a box with its top at y = 0, forward from 19 m to 25 m (z from −25 to −19), x from −1.5 to 3.
  Its near edge at forward 19 m (`kFloorStart`) is **the ledge**: nothing is below it, so a character that
  leaves it falls past the ring-out kill plane (`brawlerRingout::StaticData::killPlaneHeight`, −5 m by
  default).
- **Ramp:** a slab turned 20° about the right axis (`kRampAngleDeg`), whose top face rises from the floor at
  forward 20.5 m (`kRampFoot`) to 0.3 m at forward ≈ 21.32 m (`kRampTop`). It is 1.2 m wide (x from −0.6
  to 0.6).
- **Plateau and step:** a 0.3 m high box (`kStepHeight`) from the top of the ramp to forward 21.8 m
  (`kStepEdge`), where it ends in a 0.3 m step down to the floor.

The statics are world-category boxes that block every brawler category, with friction 0.7 and
restitution 0.3, the values the og-simulation-tests Jolt rigs give an imported floor.

## 3. The characters

Two characters: A (id 1, slot 0) spawns at (0, 1.5, −20) and B (id 2, slot 1) at (1.8, 1.5, −20).
B's ring-out respawn point (spawn slot 1) is (1.85, 1.5, −22.415), in front of where A's walk ends. The script
(`kInputScript`) and its schedule are in `InteractionGoldenTraceScenario-rationale.md` §1.

The guard aims are the two sides of `wouldGuardBlock`: the attacker 0.6 rad off the guard's forward,
inside the outer shield angle and outside the middle section, once on each side
(`kGuardBlocksRightSwing`, `kGuardBlocksLeftSwing`).

## 4. Why these numbers

- **The respawn spacing is 1.85 m, not 1.8.** `JoltSpatialQueryAdapter` sorts an overlap report by the
  peer-stable hit key (`JoltQueryHitKey`: simulatable id, then declaration index), so a character's body
  sphere (the radial's body, declaration 0) comes before its guard sphere (declaration 1). The projectile
  detector takes the first contact. So a projectile is blocked only
  on a tick where it overlaps the guard sphere (radius 0.4 m) and not yet the body sphere (radius 0.3 m).
  The projectile moves about 0.133 m a tick. At 1.8 m spacing its tick positions step over that 0.1 m band
  and the shot hits. At 1.85 m one tick lands inside it.
- **The knockback swing's side and the walk's end** are the script's (`InteractionGoldenTraceScenario-rationale.md`
  §2).

## 5. Coverage

The coverage the script reaches, and what the scenario leaves out (the dash, `committedStepDir`), moved with the
script: `InteractionGoldenTraceScenario-rationale.md` §3.
