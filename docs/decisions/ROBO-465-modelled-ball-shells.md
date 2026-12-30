# ROBO-465: Balls are modelled shells with an aimed gun mount

- Status: Accepted
- Date: 2026-12-30
- Affects: `game/src/Skins.h`, `game/src/ShellModel.cpp`, `game/src/Player.cpp` (`render`), `game/src/Weapon.cpp` (`render`), `game/src/CUserLogin.cpp`, `engine/dko` (`dkoTintMaterial`); ROBO-465; supersedes [ROBO-258](ROBO-258-full-colour-skins-with-team-mask.md), amends [ROBO-264](ROBO-264-art-pack-checks-and-fixture.md), [ROBO-280](ROBO-280-theme-pack-over-the-art-pack.md) and [ROBO-285](ROBO-285-remove-bv2-shaped-assets.md)

## Context
- The owner replaces the painted face skins with 28 modelled shells, each with a free, a blue and a red version (art pack 31).
- Packets carry a skin name in 7 bytes. Physics and hits use a sphere of radius 0.25 and never read a model.

## Decision
- **Names:** `ballNN`, mapped to model ids by the table `skins::SHELLS`. No id is built from peer text. Model ids and language keys keep the handoff's names; players see the owner's names (2026-12-30), so `auger` is Spinner. The handoff's 29th ball, Vortex, is out.
- **Drawing:** the shell replaces the sphere and rolls with the ball's matrix, every shell at the same scale. The gun mount follows the aim. Both load on first use and stay until the game ends.
- **Colour:** the shell version and grip colour are chosen at each draw from the mode and the team, so nothing goes stale. A player on a team always has the team shell, also with `cl_teamIndicatorType` 1 or 2, which adds the glow.
- **Grip:** `dkoTintMaterial` colours one named material for the next draws. The shared model keeps no player's colour.
- **Old faces:** removed with their texture code (owner 2026-12-30). The default is Gravel, `ball27`. A saved or received name that is no shell is Gravel.
- **Fallback:** without its shell a ball is a plain sphere in the grip's colour. Without its mount a gun is the old model.
- **Layer colours:** `cl_redDecal` no longer changes a ball either. The cvars and packet fields stay, so the protocol is unchanged.
- **Appearance page:** each card draws its shell in 3D; the clicked one turns.

## Consequences
- Every vertex is transformed on the CPU. On the owner's Mac, 18 cards cost about 4 ms a frame and 16 bots about 3 ms, at up to 120 frames per second. Shells load in 2 to 9 ms when first drawn.
- The art pack download grows from 55 MB to 77 MB.
- A client from before this change draws every new ball as its default face, and its player shows here as Gravel.
- Shell names are product names and stay in English until someone translates them.
- Rejected: the handoff's picker icons (the scope item asks for 3D previews, so pack 31 leaves them out).
