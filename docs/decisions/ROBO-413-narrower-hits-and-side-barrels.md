# ROBO-413: Narrower hits and dual machine gun side barrels keep the original balance

- Status: Accepted
- Date: 2026-12-25
- Affects: `Game::shootSV`, the photon beam in `Game::update`, `ShotRay.h`, `Weapon::shoot`, `Bot::update`, cvars `sv_dualShotSide` and `sv_*HitRadius`; amends [ROBO-359](ROBO-359-direct-fire-starts-at-the-ball.md)

## Context
- Shots from the ball's centre (ROBO-359) and positions every tick (ROBO-360) made guns hit moving balls more often than in BV2, at the same damage. In fights between two real clients at 33 ms ping, moving balls died 10 to 34% sooner than in v0.0.1 with BV2's Pro damage values.
- The dual machine gun changed most: its barrels fired 0.224 units either side of the aim line, and since ROBO-359 it fired from the centre.

## Decision
- The dual machine gun fires from 0.224 (`sv_dualShotSide`) right and left of the aim line in turn, parallel to it, for players and bots. The number is ours, not the model's. Other direct-fire guns keep the centre ray.
- The distance at which a shot counts as a hit is a server variable per gun: SMG and chain gun 0.20, shotgun 0.22, sniper 0.17, photon rifle 0.20 and its beam 0.30 (was 0.35), dual machine gun 0.25. It was 0.25 for all. Flamethrower (0.50), rockets, throws, melee and minibots are unchanged.
- Rejected: 20% more health or 17% less damage. The sniper would still kill moving balls about 40% sooner than BV2, still balls would die later, and the sniper's and shotgun's one-shot kills would go.
- Rejected: turning ROBO-360 off. It brings back balls drawn behind where the server tests hits.

## Consequences
- A shot that grazes the drawn ball's edge (radius 0.25) misses.
- Hit radii are read only by the server, so tuning them needs no new client. The side barrels need one: an older client keeps firing the dual machine gun from the centre.
- A ball almost on top of the shooter is missed, because the ray starts 0.4 ahead: closer than 0.23 units between centres for the sniper, 0.20 for the SMG, chain gun and photon rifle, 0.18 for the shotgun, 0.29 for the dual machine gun's side barrels (0.15 before).
