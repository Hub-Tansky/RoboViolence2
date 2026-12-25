# ROBO-359: Direct fire starts at the ball, not at the weapon model's muzzle

- Status: Accepted, amended by [ROBO-413](ROBO-413-narrower-hits-and-side-barrels.md) (dual machine gun)
- Date: 2026-12-19
- Affects: `game/src/ShotRay.h`, `Weapon::shoot`, `Game::shoot`, remote shot effects in `ClientRecv.cpp`; ROBO-359

## Context
- BV2 started a direct-fire shot at the model's `flashN` marker and, with `cl_preciseCursor`, turned the ball so that marker pointed at the cursor. Inside 1.5 units and for dual guns it aimed from the centre instead, so the ray ran parallel to the aim line, offset by the marker.
- Art pack 21 moved the markers about 0.27 units to the side (BV2: 0.08 to 0.22). A zero-spread sniper shot at a still target one unit ahead passed 0.27 from its centre and missed the 0.25 sphere. A model edit changed hits.

## Decision
- The server-tested ray for direct fire (`PROJECTILE_DIRECT`) starts `sv_shotForward` units (default 0.4, about BV2's SMG and chain-gun muzzles) ahead of the ball's centre, at ball height, and points from the centre at the cursor at fire time.
- Flash, smoke, brass and trails still start at the model's marker (`Weapon::visualMuzzle`), falling back to the ray's start. A model without markers still fires.
- Rockets, throws and melee keep their old origins. Packet formats, spread, hit radius and wall clipping are unchanged.

## Consequences
- A centred shot hits what the cursor is on at any range and with any model. The direction uses the cursor at fire time, so direct fire no longer uses the facing angle from the previous tick.
- `cl_preciseCursor` now only turns the model so its muzzle faces the cursor.
- Photon and flamethrower distance damage measure from the new start, at most a few tenths of a unit from the old one.
