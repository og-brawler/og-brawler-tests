<!-- SPDX-License-Identifier: BUSL-1.1 -->
# ProjectileDrawPinsTest — rationale

Source: `ProjectileDrawPinsTest.cpp`. This file has no guards document: nothing in it needs a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A27 (2026-12-08), the grouped draws.

## 1. What it pins

In each of `PresentationDrawListTest.cpp`'s 117 scenarios, the projectile's group of the pass's draw list
(`brawlerProjectile::visualize`, `BrawlerPresentation-rationale.md` §3 in og-brawler) must be, call for call and bit for
bit, the projectile's calls of the list recorded from the code before A27. The table holds each scenario's call count
and FNV-1a hash of that run; the scenarios without a live projectile or a block sphere draw no projectile call.

How the list was recorded, and where the pass's list is cut into groups: `PresentationDrawListTest-rationale.md` §3.

## 2. Seen failing

With the two A27 faults (an arc of the aim circle dropped, the arrow drawn outside the indicator frame), this case stays
green: neither touches the projectile's calls, and the cut after the other attack's group follows that group's own count.
