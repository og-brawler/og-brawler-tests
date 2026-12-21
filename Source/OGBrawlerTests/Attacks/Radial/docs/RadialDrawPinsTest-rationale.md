<!-- SPDX-License-Identifier: BUSL-1.1 -->
# RadialDrawPinsTest — rationale

Source: `RadialDrawPinsTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A27 (2026-12-08), the grouped draws.

## 1. What it pins

In each of `PresentationDrawListTest.cpp`'s 117 scenarios, the radial's group of the pass's draw list (the swing, the aim
circle, the targets and the block prediction, `BrawlerPresentation-rationale.md` §3 in og-brawler) must be, call for call
and bit for bit, the radial's calls of the list recorded from the code before A27. The table holds each scenario's
call count and FNV-1a hash of that run.

How the list was recorded, how each call's group was labelled (the aim's calls among them), and where the pass's list is
cut into groups: `PresentationDrawListTest-rationale.md` §3. 14 legacy-arc rows were re-recorded on 2026-12-21, when a
character without live input began to aim along its relayed input (that file's §4).

## 2. Seen failing

One arc of the aim circle dropped (`dAttackAimVisualization::detail::drawAimIndicator`'s outer arc) fails this case on
every scenario with a visualization input, and the other attack's and the core's cases pass.
