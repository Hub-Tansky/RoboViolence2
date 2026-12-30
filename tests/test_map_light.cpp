// ROBO-295: map lighting (game/src/MapLight.h): glow placement is deterministic and local, the sun shadow falls away from
// the sun behind walls, light pools stop at walls, and light never passes the readability cap
#include "MapLight.h"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace bv2;
using namespace bv2::light;

static int g_fail = 0;

static void check(bool ok, const char* what)
{
	if (!ok)
	{
		std::printf("FAIL: %s\n", what);
		g_fail = 1;
	}
}

static Grid open(int w, int h)
{
	Grid g;
	g.w = w, g.h = h;
	g.heights.assign((size_t)w * h, 0);
	return g;
}

static void set(Grid& g, int x, int y, int h)
{
	g.heights[(size_t)y * g.w + x] = h;
}

// light map value (channel 0) at the centre of cell (x, y), T texels a cell
static float at(const std::vector<float>& L, const Grid& g, int T, int x, int y)
{
	const int tx = x * T + T / 2, ty = y * T + T / 2;
	return L[((size_t)ty * g.w * T + tx) * 3];
}

static bool same(const Lights& a, const Lights& b)
{
	if (a.glows.size() != b.glows.size() || a.emitters.size() != b.emitters.size())
		return false;
	for (size_t i = 0; i < a.glows.size(); ++i)
	{
		const Glow &p = a.glows[i], &q = b.glows[i];
		if (p.place != q.place || p.cell != q.cell || p.x != q.x || p.y != q.y || p.face != q.face || p.rot != q.rot || p.phase != q.phase)
			return false;
	}
	return true;
}

int main()
{
	// a 40 x 40 yard with wall runs every 6 cells: enough faces and open cells for every look to place something
	Grid g = open(40, 40);
	for (int y = 3; y < 40; y += 6)
		for (int x = 2; x < 38; ++x)
			set(g, x, y, 1 + (x / 7) % 3);

	for (int look = 0; look < LOOK_COUNT; ++look)
	{
		const Lights a = placeLights(g, look), b = placeLights(g, look);
		check(same(a, b), "the same map places the same lights");
		for (const Glow& G : placeLights(g, look, false).glows)
			check(G.place != ON_FLOOR, "no floor glows without the look's glow art");
		const LookLight& L = LOOK_LIGHTS[look];
		bool anyGlow = !a.glows.empty() || !a.emitters.empty();
		check(anyGlow, "every look places glows or emitters on a big map");
		for (const Glow& G : a.glows)
		{
			if (G.place == ON_FLOOR)
			{
				check(g.at(G.x, G.y) == 0, "floor glows sit on floor");
				for (int s = 0; s < 4; ++s)
					check(g.at(G.x + decor::DIR_X[s], G.y + decor::DIR_Y[s]) == 0, "floor glows only in the open");
				check(G.cell == L.floorCells[0] || G.cell == L.floorCells[1], "floor glow cell from the look");
			}
			else if (G.place == ON_FACE)
			{
				check(g.at(G.x, G.y) > 0, "face glows sit on walls");
				check(g.at(G.x + decor::DIR_X[G.face], G.y + decor::DIR_Y[G.face]) == 0, "face glows look onto the floor");
				check(G.z >= 0 && G.z < g.at(G.x, G.y), "face glows inside the wall's height");
			}
			else
				check(g.at(G.x, G.y) > 0 && G.z == (float)g.at(G.x, G.y), "top glows sit on wall tops");
			check(G.phase >= 0 && G.phase <= 1, "phase 0..1");
		}

		// light stays inside the readability cap and never goes negative
		const std::vector<float> light = bakeLight(g, look, a, 4);
		check(light.size() == (size_t)g.w * 4 * g.h * 4 * 3, "light map size");
		float lo = 9, hi = -9;
		for (float v : light)
			lo = v < lo ? v : lo, hi = v > hi ? v : hi;
		check(lo >= 0 && hi <= MAX_LIGHT, "light within 0..MAX_LIGHT");
		check(hi > 0.5f, "a light map is not black");
	}

	// editing one cell only moves the lights of the 3 x 3 block around it (seeds from MapDecor, ADR ROBO-292)
	{
		Grid e = g;
		set(e, 20, 20, 2);
		for (int look = 0; look < LOOK_COUNT; ++look)
		{
			const Lights a = placeLights(g, look), b = placeLights(e, look);
			auto farFromEdit = [](const Glow& G)
			{ return std::abs(G.x - 20) > 2 || std::abs(G.y - 20) > 2; };
			size_t na = 0, nb = 0;
			for (const Glow& G : a.glows)
				na += farFromEdit(G);
			for (const Glow& G : b.glows)
				nb += farFromEdit(G);
			check(na == nb, "an edit doesn't move lights far from it");
		}
	}

	// sun shadow: Wasteland's sun is up and to the right, so a tall wall shades the floor down and to the left of it
	{
		Grid s = open(12, 12);
		set(s, 6, 6, 5);
		const LookLight& L = LOOK_LIGHTS[LOOK_WASTELAND];
		check(sunShadow(s, L, 5.5f, 5.5f, 0) > 0.9f, "the floor below-left of a tall wall is in its shadow");
		check(sunShadow(s, L, 7.5f, 7.5f, 0) == 0, "the floor above-right of it is in the sun");
		check(sunShadow(s, L, 6.5f, 6.5f, 5) == 0, "the wall's own top is in the sun");
		Grid low = open(12, 12);
		set(low, 6, 6, 1);
		check(sunShadow(low, L, 3.5f, 3.5f, 0) == 0, "a low wall casts a short shadow");
		check(sunShadow(s, L, 3.5f, 3.5f, 0) > 0.5f, "a tall wall casts a long one");
	}

	// a shadow's edge runs straight from the wall's corner toward the sun's far side, sharp at the wall and softer away
	// from it (ROBO-469)
	{
		Grid s = open(14, 14);
		set(s, 9, 9, 3);
		const LookLight& L = LOOK_LIGHTS[LOOK_WASTELAND];
		// distance across the edge that leaves corner (9, 10) down-left, where the shade first and last changes
		auto edge = [&](float along, float& from, float& to)
		{
			from = 9, to = -9;
			for (float off = -0.6f; off <= 0.6f; off += 0.01f)
			{
				const float shade = sunShadow(s, L, 9 - (along + off) * 0.70710678f, 10 - (along - off) * 0.70710678f, 0);
				if (shade > 0 && shade < 1)
					from = off < from ? off : from, to = off > to ? off : to;
			}
		};
		float width = 0;
		for (float along = 0.3f; along < 2.2f; along += 0.1f)
		{
			float from, to;
			edge(along, from, to);
			check(from <= to && std::fabs(from + to) < 0.06f, "the shadow's edge is centred on a straight line");
			check(to - from > width - 0.03f, "the edge gets softer away from the wall");
			width = to - from;
		}
		float from, to;
		edge(0.3f, from, to);
		check(to - from < 0.1f && width > 0.35f, "sharp at the wall, soft at the shadow's end");
	}

	// after an edit the cells relitCells names, baked alone, give the same map as a full bake (ROBO-469)
	for (int look = 0; look < LOOK_COUNT; ++look)
		for (const int height : {0, 1, 5})
		{
			const int T = 4;
			Grid e = g;
			set(e, 20, 20, height), set(e, 21, 21, height);
			const CellRect r = relitCells(g, e);
			check(r.x1 - r.x0 < 20 && r.y1 - r.y0 < 20, "an edit relights only its surroundings");
			const int width = 256; // wider than the map, as a power-of-two texture is
			auto texels = [&](const Grid& m)
			{
				std::vector<unsigned char> t((size_t)width * m.h * T * 4, 128);
				storeLight(bakeLight(m, look, placeLights(m, look), T), {0, 0, m.w, m.h}, T, width, t);
				return t;
			};
			std::vector<unsigned char> edited = texels(g);
			const std::vector<unsigned char> full = texels(e);
			check(height != 5 || edited != full, "a tall wall changes the light");
			storeLight(bakeLight(e, look, placeLights(e, look), T, r), r, T, width, edited);
			check(edited == full, "a partial bake matches a full one");
		}
	check(relitCells(g, g).empty(), "no edit, nothing to relight");
	{
		// the editor adds and removes lines
		const Grid one = open(40, 40);
		const CellRect a = relitCells(one, open(40, 41)), b = relitCells(one, open(39, 40));
		check(a.x0 == 0 && a.y0 == 0 && a.x1 == 40 && a.y1 == 41 && b.x0 == 0 && b.y0 == 0 && b.x1 == 39 && b.y1 == 40, "a map of another size is relit whole");
	}

	// light pools stop at walls
	{
		Grid p = open(12, 5);
		for (int y = 0; y < 5; ++y)
			set(p, 6, y, 3);
		Lights l;
		Glow G;
		G.place = ON_FLOOR, G.x = 4, G.y = 2, G.poolX = 4.5f, G.poolY = 2.5f, G.poolRadius = 4, G.pool = 0.5f;
		l.glows.push_back(G);
		const std::vector<float> base = bakeLight(p, LOOK_FOUNDRY, Lights(), 4), lit = bakeLight(p, LOOK_FOUNDRY, l, 4);
		check(at(lit, p, 4, 4, 2) > at(base, p, 4, 4, 2) + 0.2f, "a pool lights the floor around it");
		check(at(lit, p, 4, 7, 2) == at(base, p, 4, 7, 2), "a pool doesn't light through a wall");

		// and its edge behind a wall's corner is soft (ROBO-469)
		Grid c = open(12, 12);
		set(c, 6, 6, 3);
		check(poolVisible(c, 4.5f, 5.5f, 4.5f, 8.5f) == 1, "the whole light shows in the open");
		check(poolVisible(c, 4.5f, 5.5f, 8.5f, 7.0f) == 0, "none of it behind the wall");
		bool partly = false;
		for (float y = 5; y < 7; y += 0.05f)
		{
			const float seen = poolVisible(c, 4.5f, 5.5f, 8.5f, y);
			partly = partly || (seen > 0 && seen < 1);
		}
		check(partly, "a part of it at the edge");
	}

	// flicker stays calm: nothing flashes
	{
		Glow G;
		G.cell = GC_FACE_LAMP, G.phase = 0.3f;
		float lo = 9, hi = -9;
		for (float t = 0; t < 30; t += 0.01f)
		{
			const float f = flicker(G, t);
			lo = f < lo ? f : lo, hi = f > hi ? f : hi;
		}
		check(lo >= 0.65f && hi <= 1.0f, "flicker within 0.65..1");
	}

	if (!g_fail)
		std::printf("map_light: ok\n");
	return g_fail;
}
