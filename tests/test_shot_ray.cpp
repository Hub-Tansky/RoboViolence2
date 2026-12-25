// ROBO-359: a centred direct-fire shot hits what the cursor is on. The ray started at the weapon model's flash marker,
// so pack 21's markers moved a zero-spread sniper shot 0.27 from a target one unit away (radius 0.25) and it missed.
#include "ShotRay.h"

#include <cmath>
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char* what)
{
	if (!ok)
		std::printf("FAIL %s\n", what), ++failures;
}

// Game::shootSV: decode the packet, run the ray 128 units (zero spread), then segmentToSphere (Helper.cpp:464)
static float missBy(const int16_t p1[3], const int16_t p2[3], const float c[3])
{
	float o[3], d[3];
	for (int i = 0; i < 3; ++i)
		o[i] = p1[i] / 100.0f, d[i] = p2[i] / 100.0f * 128;
	d[2] *= .5f;
	const float len2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
	float t = ((c[0] - o[0]) * d[0] + (c[1] - o[1]) * d[1] + (c[2] - o[2]) * d[2]) / len2;
	t = t < 0 ? 0 : t > 1 ? 1
						  : t;
	float s = 0;
	for (int i = 0; i < 3; ++i)
	{
		const float r = o[i] + d[i] * t - c[i];
		s += r * r;
	}
	return std::sqrt(s);
}

int main()
{
	const float px = 20, py = 20, pz = .25f, forward = .4f;
	const float PI_F = 3.14159265f;

	// Cardinal and diagonal shots at 1 and 4 units, and either side of BV2's 1.5 muzzle-correction cutoff
	for (int k = 0; k < 8; ++k)
		for (float range : {1.0f, 1.4f, 1.6f, 4.0f})
		{
			const float a = k * PI_F / 4;
			const float target[3] = {px + std::cos(a) * range, py + std::sin(a) * range, .25f};
			const shotray::Ray r = shotray::directFire(px, py, pz, target[0], target[1], 0, forward);
			int16_t p1[3], p2[3];
			shotray::encode(r, p1, p2);
			char what[96];
			std::snprintf(what, sizeof(what), "centred shot at %d degrees, %.1f units passes within 0.05", k * 45, range);
			check(missBy(p1, p2, target) < .05f, what);
		}

	// The facing angle is all the weapon model changes (cl_preciseCursor turns the muzzle onto the cursor); the ray
	// ignores it, so moved, swapped or missing flash markers leave it alone
	const shotray::Ray a = shotray::directFire(px, py, pz, px + 1, py, 0, forward);
	const shotray::Ray b = shotray::directFire(px, py, pz, px + 1, py, -73.5f, forward);
	bool same = true;
	for (int i = 0; i < 3; ++i)
		same = same && a.origin[i] == b.origin[i] && a.dir[i] == b.dir[i];
	check(same, "the facing angle does not change the ray");

	// The origin sits sv_shotForward ahead of the centre, at the ball's height, and the ray is horizontal
	check(std::fabs(a.origin[0] - (px + forward)) < 1e-5f && a.origin[1] == py && a.origin[2] == pz, "origin is forward of the centre");
	check(a.dir[2] == 0 && std::fabs(a.dir[0] - 1) < 1e-6f, "ray is horizontal toward the cursor");

	// A cursor on the ball's centre fires where the ball faces (angle 0 faces +y, -90 faces +x)
	const shotray::Ray up = shotray::directFire(px, py, pz, px, py, 0, forward);
	const shotray::Ray right = shotray::directFire(px, py, pz, px, py, -90, forward);
	check(std::fabs(up.dir[1] - 1) < 1e-5f && std::fabs(right.dir[0] - 1) < 1e-5f, "cursor on the centre falls back to the facing angle");

	// ROBO-413: the dual machine gun's barrels sit either side of the aim line and fire parallel to it
	for (int k = 0; k < 8; ++k)
	{
		const float t = k * PI_F / 4;
		const shotray::Ray aim = shotray::directFire(px, py, pz, px + std::cos(t), py + std::sin(t), 0, forward);
		const shotray::Ray gun[2] = {shotray::fromBarrel(aim, 0, .224f), shotray::fromBarrel(aim, 1, .224f)};
		for (int s = 0; s < 2; ++s)
		{
			// how far right of the aim line the ray starts
			const float right = (gun[s].origin[0] - aim.origin[0]) * aim.dir[1] - (gun[s].origin[1] - aim.origin[1]) * aim.dir[0];
			const float ahead = (gun[s].origin[0] - px) * aim.dir[0] + (gun[s].origin[1] - py) * aim.dir[1];
			check(std::fabs(right - (s ? -.224f : .224f)) < 1e-4f, "barrel 0 fires 0.224 right of the aim line, barrel 1 as far left");
			check(std::fabs(ahead - forward) < 1e-4f && gun[s].origin[2] == pz, "a barrel is as far ahead as the centre ray");
			check(gun[s].dir[0] == aim.dir[0] && gun[s].dir[1] == aim.dir[1], "a barrel fires parallel to the aim line");
		}
	}

	// An enemy pressed against the ball, its centre behind the origin, is still hit
	const float touching[3] = {px + .3f, py, .25f};
	int16_t p1[3], p2[3];
	shotray::encode(shotray::directFire(px, py, pz, px + 3, py, 0, forward), p1, p2);
	check(missBy(p1, p2, touching) <= .25f, "an enemy touching the ball is hit");

	// A target beside the line stays a miss: the ball's radius is unchanged
	const float beside[3] = {px + 2, py + .3f, .25f};
	check(missBy(p1, p2, beside) > .25f, "a target 0.3 beside the line is missed");

	// The old ray: pack 21's sniper marker (0.275 right, 0.56 ahead) as origin, aimed from the centre inside 1.5 units
	shotray::Ray old = shotray::directFire(px, py, pz, px, py + 1, 0, 0);
	old.origin[0] += .275f, old.origin[1] += .56f;
	shotray::encode(old, p1, p2);
	const float ahead[3] = {px, py + 1, .25f};
	check(missBy(p1, p2, ahead) > .25f, "control: a marker-based origin misses a target one unit ahead");

	if (failures)
		return 1;
	std::printf("ok: shot ray\n");
	return 0;
}
