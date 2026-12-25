// Direct-fire shot ray (ROBO-359): the ray the server tests starts at the ball and points at the cursor. It never
// reads the weapon model, so a new model's muzzle markers can't move it; flashes, smoke and trails still start at the
// model's muzzle. Plain C++: tests/test_shot_ray.cpp drives it.
#pragma once

#include <cmath>
#include <cstdint>

namespace shotray
{
	struct Ray
	{
		float origin[3];
		float dir[3]; // horizontal unit vector
	};

	// The ball at (px, py, pz) fires at the cursor (cx, cy). The origin is forward map units ahead of the ball's
	// centre at its height (sv_shotForward). A cursor on the centre falls back to the facing angle in degrees
	// (Player's currentCF.angle: 0 faces +y, positive turns toward -x).
	inline Ray directFire(float px, float py, float pz, float cx, float cy, float angleDeg, float forward)
	{
		float dx = cx - px, dy = cy - py;
		float len = std::sqrt(dx * dx + dy * dy);
		if (len < 0.001f)
		{
			const float a = angleDeg * 0.0174532925f;
			dx = -std::sin(a);
			dy = std::cos(a);
			len = 1;
		}
		Ray r;
		r.dir[0] = dx / len;
		r.dir[1] = dy / len;
		r.dir[2] = 0;
		r.origin[0] = px + r.dir[0] * forward;
		r.origin[1] = py + r.dir[1] * forward;
		r.origin[2] = pz;
		return r;
	}

	// The dual machine gun fires from its barrels in turn (ROBO-413): barrel 0 is `side` map units right of the aim line
	// (sv_dualShotSide), barrel 1 as far left. The direction stays the same, so the two lines of fire are parallel.
	inline Ray fromBarrel(Ray r, int barrel, float side)
	{
		const float s = barrel == 0 ? side : -side;
		r.origin[0] += r.dir[1] * s;
		r.origin[1] -= r.dir[0] * s;
		return r;
	}

	// net_clsv_player_shoot carries origin and direction in hundredths (Game::shoot); Game::shootSV divides by 100
	inline void encode(const Ray& r, int16_t p1[3], int16_t p2[3])
	{
		for (int i = 0; i < 3; ++i)
		{
			p1[i] = (int16_t)(r.origin[i] * 100);
			p2[i] = (int16_t)(r.dir[i] * 100);
		}
	}
}
