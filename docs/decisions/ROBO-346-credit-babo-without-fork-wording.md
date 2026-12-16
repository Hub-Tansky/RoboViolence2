# ROBO-346: Credit BaboViolent 2 without calling the game a fork

- Status: Accepted
- Date: 2026-12-16
- Affects: `README.md`, `ARCHITECTURE.md`, `vcpkg.json`, packaging texts (ROBO-345), rv2-website, rv2-docs `10-public/faq.md`; owner 2026-12-16; amends [ADR 0008](0008-display-name-robo-violence-2.md) and [ADR 0019](0019-in-game-name-and-fork-credits.md)

## Context
- ADR 0008 had docs, README and OS-visible names say "unofficial fork"; ADR 0019 put an unofficial-fork line in the in-game credits.
- Owner: "(unofficial fork of BaboViolent 2) should be removed from everywhere"; describe the game as the website does.

## Decision
- Player-facing and repo texts describe Robo Violence 2 as "a free top-down multiplayer arena shooter" and never call it a fork or revival.
- The credit stays, worded "built on the GPLv3 source release of BaboViolent 2" (owner OK 2026-12-16). The repo README credit also links the source and notes that the game is not affiliated with or endorsed by the original authors.
- Display name and identifiers from ADR 0008 are unchanged.

## Consequences
- New texts must not reintroduce "fork", "revival" or "continue the story".
- Historical ADRs and done backlog items keep their old wording.
- Rejected: dropping the BaboViolent 2 credit entirely (the code is GPLv3 and the original authors deserve the credit; owner kept it).
