<!-- SPDX-License-Identifier: BUSL-1.1 -->
# GoldenUnionCheckTest — rationale

Source: `GoldenUnionCheckTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A25a (2026-12-10), the union check of design §8 item 6; task A25b
(2026-12-10) made it compare stored traces only. Task G2 deletes it, with the unsplit traces it reads.

## 1. What it proves

The traces each scene stores per owner (`GoldenTraceScene-rationale.md` §7), taken together, hold exactly what the
scene's unsplit trace holds, the one task A0c stored and that stays in `GoldenTrace/` until G2. There is one case per
scene: the flat and slope goldens and the four reference scenes (core, radial, projectile, interaction). A case runs no
scene and includes no scenario header: it reads only stored files. Each golden and its envelope are included inside a
namespace of their own, behind `__has_include`, from the folder that holds them: the unsplit pair from `GoldenTrace/`,
the per-owner pairs from `GoldenTrace/`, `../Attacks/Radial/`, `../Attacks/Projectile/` and `../Attacks/Interaction/`.
A missing file fails its case.

## 2. The golden, by name

- The headers agree: format version, frame codes, units, dt and scenario length (the floats bit for bit), the
  generator, and the sample ticks.
- Each stored owner field maps to one unsplit field by its name. The unsplit name is read with its second segment
  `body<digits>` as `body` (`A.body1.GuardAxis.position` is `A.body.GuardAxis.position`), and only that segment: it
  must be followed by a dot, and a `body<digits>` anywhere else in a name, or at its end, is kept (`A.hit.body7` stays
  `A.hit.body7`). A `static_assert` on `unsplitBodyName` pins those cases. The two fields have the same tag and
  component count, and no unsplit field is mapped twice.
- Every value of every mapped field is equal bit for bit (`std::bit_cast<uint64_t>`) on every sample. A difference
  only between +0 and -0 is a difference: it is counted on its own and fails the case.
- The unsplit fields no stored owner maps are exactly the fields of the owner the scene does not store, and each of
  them holds one value, bit for bit, on every sample. Only the core and radial scenes have such an owner, the
  projectile's. The case takes the owner's field names from a stored trace of that owner (the interaction scene's,
  without its character prefix) and expands them with each of the scene's character prefixes; an unsplit field that is
  unmapped and not in that list fails the case, as does a listed field that is mapped or missing.

So every unsplit value is either compared with a stored value or proved constant, and the case checks that count
against the unsplit trace's value count.

## 3. The envelope

The envelope headers (format version, run count, frame codes, units), the nudge list and the ticks are equal. On every
tick and for every tag, the largest value over the stored owners' envelopes equals the unsplit envelope's, bit for bit.
The unsplit envelope is the largest metric over every field; if its value is larger than every stored owner's, it came
from an owner the scene does not store, and the case says so and fails.

The check is on the largest value only, so it cannot see a stored owner's cell lowered where another owner holds the
same value or a larger one. At task A25b the radial's envelope is never alone the largest in any scene: on every cell it
equals the largest of the scene's other stored owners' or is below it. So a lowered radial cell passes the union
check, and the radial's golden case in bounds mode reads its own envelope. That is acceptable because no case fails on
an envelope: bounds mode holds every field to the fixed bound of its class (`kBounds`) and reads the envelope only
for its printed `envelopeRatio` diagnostic (`GoldenTraceFormat-rationale.md`), so a lowered cell can only raise that
printed ratio.

## 4. What a case prints

On a failure the case names the scene and lists the missing owners, the header problems, the owner fields with no
unsplit field, the repeated names, the shape mismatches, the unexpected unmapped fields, the unstored owner's fields
that are mapped or not constant, the first differing value (tick, unsplit and owner field, component, both values) and
the first differing envelope value (tick, tag, both values, the owner with the largest). Each case prints one line:

    [GoldenUnion] scene=… owners=… unstored=… unsplitFields=… ownerFields=… unstoredFields=… constantUnstoredFields=…
      samples=… valuesCompared=… differingValues=… negativeZeroOnly=… envelopeValuesCompared=… envelopeDiffering=…
      envelopeFromUnstoredOwner=…

(on one line), and a `[GoldenUnion.firstDifference]` or `[GoldenUnion.firstEnvelopeDifference]` line when a value
differs. At task A25b the core and radial scenes printed `unstoredFields=50 constantUnstoredFields=50`, and every scene
`differingValues=0` and `envelopeDiffering=0`.

## 5. Seen failing

At task A25a, when the case ran the scenes live through the three owners:

- One field dropped from the radial's owner (`radial.currenSequenceId`) failed all six cases; each listed
  `A.radial.currenSequenceId` (and every other character's) as a stored field with no live field.
- The radial's owner naming its body by index again (`body0.WeaponAxis`) failed all six cases, with the weapon's four
  fields unmapped both ways.
- The radial's owner writing `hit.meleeHits` and `hit.lastMeleeHitTick` with each other's value failed the four scenes
  where a melee hit lands (flat, slope, radial, interaction), each naming `hit.meleeHits` at its first hit tick. The
  core and projectile scenes still passed: no melee hit lands in them, so both values stay 0 and the swap writes the
  same bits. Names alone cannot catch a swap there; the scenes that exercise the field do.

At task A25b, on the stored traces: one value of the radial scene's radial trace raised by one ULP failed that scene's
case, naming the field and the tick; the radial scene's core envelope halved on tick 1, tag `p` (the one cell where it
alone is the largest) failed it on that tick and tag; and a stored name ending in `body7` was reported unmapped once the
mapping was tightened (§2), where A25a's mapping passed it. The measured runs are in the tasks' notes.
