<!-- SPDX-License-Identifier: BUSL-1.1 -->
# GoldenUnionCheckTest — rationale

Source: `GoldenUnionCheckTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A25a (2026-12-10), the union check of design §8 item 6. Task G2
deletes it, with the unsplit traces it reads.

## 1. What it proves

The three split field owners (`GoldenTraceScene-rationale.md` §6), run together on a scene, record exactly what the
unsplit owner recorded for that scene. There is one case per scene: the flat and slope goldens and the four reference
scenes (core, radial, projectile, interaction). Each case includes the scene's stored unsplit trace (its
`BrawlerJolt…Golden.inl`) inside a namespace of its own, behind `__has_include` as the golden tests do, and runs the
scene once with `goldenTraceCore::CoreGoldenFields`, `radialGolden::RadialGoldenFields` and
`projectileGolden::ProjectileGoldenFields`. The flat scene's scenario type is a copy of the flat test's, as the call
journal and the byte oracle copy it.

## 2. The comparison, by name

- The sample ticks are equal.
- Each stored field maps to one live field by its name, with any `body<digits>` segment read as `body`
  (`A.body1.GuardAxis.position` is `A.body.GuardAxis.position`), and the two have the same tag and component count.
- Every live field is mapped from exactly one stored field, and no live name repeats.
- Every value of every mapped field is equal bit for bit (`std::bit_cast<uint64_t>`) on every sample. A difference
  only between +0 and -0 is a difference: it is counted on its own and fails the case.

On a failure the case names the scene and lists the stored fields with no live field, the live fields with no stored
field, the repeated names, the shape mismatches, and the first differing value (tick, stored and live field, component,
both values). Each case prints one line, `[GoldenUnion] scene=… storedFields=… liveFields=… samples=… valuesCompared=…
differingValues=… negativeZeroOnly=…`, and a `[GoldenUnion.firstDifference]` line when a value differs.

The stored traces hold every field, both attacks' included, in every scene (the core scene's too), so a field one owner
drops fails all six cases.

## 3. Seen failing (A25a)

- One field dropped from the radial's owner (`radial.currenSequenceId`) fails all six cases; each lists
  `A.radial.currenSequenceId` (and every other character's) as a stored field with no live field.
- The radial's owner naming its body by index again (`body0.WeaponAxis`) fails all six cases, with the weapon's four
  fields unmapped both ways.
- The radial's owner writing `hit.meleeHits` and `hit.lastMeleeHitTick` with each other's value fails the four scenes
  where a melee hit lands (flat, slope, radial, interaction), each naming `hit.meleeHits` at its first hit tick. The
  core and projectile scenes still pass: no melee hit lands in them, so both values stay 0 and the swap writes the
  same bits. Names alone cannot catch a swap there; the scenes that exercise the field do.

The measured runs are in the task's notes.
