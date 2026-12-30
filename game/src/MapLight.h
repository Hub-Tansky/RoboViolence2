// ROBO-295: map lighting without shaders (ADR ROBO-289 decision 4). This file decides where the glows and particle
// emitters of a map go and bakes the light map (ambient, sun shadow from wall heights, light shafts, light pools); it
// knows nothing about OpenGL, so tests/test_map_light.cpp checks it. MapRender.cpp draws the light map over the floor
// and the walls (modulate 2x: 0.5 leaves a texel as it is), the glow sprites additively, and spawns the particles.
// Placement uses the same seeds as the map pieces (MapDecor.h, ADR ROBO-292): every client sees the same lights, and
// editing a cell only moves the lights next to it. Glow art: rv2-docs map-art-round-b HANDOFF-MAPB.md (cell roles).
#ifndef BV2_MAP_LIGHT_H
#define BV2_MAP_LIGHT_H

#include "MapDecor.h"
#include "MapThemes.h"

#include <cmath>
#include <vector>

namespace bv2
{
	namespace light
	{
		using decor::Grid;

		// Cells of the glow_sprites atlas (4 x 4, from 0, top row first), the same roles in every look
		enum GlowCell
		{
			GC_POOL_ROUND = 0,
			GC_POOL_OVAL,
			GC_SHAFT,
			GC_SPILL, // bright along the bottom edge: "bottom" = toward the wall the light comes from
			GC_FLOOR_A, // Foundry: lava crack
			GC_FLOOR_B, // Foundry: lava crack with a pool
			GC_FLOOR_GRATE,
			GC_FLOOR_COALS,
			GC_FACE_VENT,
			GC_FACE_LAMP,
			GC_FACE_SCREEN,
			GC_FACE_SLIT,
			GC_TOP_VENT,
			GC_TOP_STACK,
			GC_TOP_INDICATOR,
			GC_TOP_SKYLIGHT
		};

		enum GlowPlace
		{
			ON_FLOOR = 0,
			ON_FACE,
			ON_TOP
		};

		enum EmitKind
		{
			EMIT_NONE = 0,
			EMIT_EMBERS,
			EMIT_SMOKE,
			EMIT_STEAM,
			EMIT_DUST,
			EMIT_SPARKS
		};

		// Art from map art round B (ROBO-294). A look or pack without it still lights the map: the game makes its own soft
		// glow and the particles use the stock smoke and glow textures.
		const char* const GLOW_SPRITES = "glow_sprites"; // in textures/themes/<look>/, 4 x 4, light on black
		enum Effect
		{
			EFFECT_EMBER = 0,
			EFFECT_SMOKE,
			EFFECT_STEAM,
			EFFECT_DUST,
			EFFECT_COUNT
		};
		const char* const EFFECT_TEXTURES[EFFECT_COUNT] = {"textures/effects/ember", "textures/effects/smoke_soft",
														   "textures/effects/steam", "textures/effects/dust"};

		struct Colour
		{
			float r, g, b;
		};

		// How a look is lit. Light values multiply the art: 1 = as drawn; the light map stores them halved.
		struct LookLight
		{
			float ambient;
			Colour tint; // multiplies the whole light
			float sunX, sunY; // direction toward the sun on the floor plane (unit length)
			float sunRun; // shadow length in cells per unit of wall height
			float shadow; // light taken away in a full shadow, 0..1
			float shafts; // light added in a light shaft band
			float glowStrength; // glow sprites, additive
			int floorPerMille, facePerMille, topPerMille, dustPerMille; // how many cells, faces, tops, open cells get one
			int floorCells[2], faceCells[2], topCell; // glow cells used
			Colour floorColour, faceColour;
			float floorPool, facePool; // strength of the light pool a glow throws on the floor
			int floorEmit, faceEmit, topEmit;
		};

		// The four looks, in MapLook order. Readability rule (ROBO-289 decision 5): light never gets past MAX_LIGHT, the
		// colours keep out of team red and blue (Foundry is amber), and nothing flashes.
		const LookLight LOOK_LIGHTS[LOOK_COUNT] = {
			// Wasteland: low warm sun from the upper right, long shadows, light shafts through dust, few warm vents
			{0.95f, {1.05f, 0.98f, 0.90f}, 0.70710678f, 0.70710678f, 1.0f, 0.50f, 0.22f, 0.45f, 0, 12, 0, 12, {GC_FLOOR_GRATE, GC_FLOOR_GRATE}, {GC_FACE_VENT, GC_FACE_SLIT}, GC_TOP_VENT, {1.0f, 0.80f, 0.55f}, {1.0f, 0.80f, 0.55f}, 0.0f, 0.30f, EMIT_NONE, EMIT_DUST, EMIT_NONE},
			// Foundry: dark hall, lava cracks in the floor and furnace vents in the walls, embers and smoke
			{0.78f, {0.97f, 0.97f, 1.0f}, 0.70710678f, 0.70710678f, 0.5f, 0.18f, 0.0f, 1.0f, 20, 70, 15, 0, {GC_FLOOR_A, GC_FLOOR_B}, {GC_FACE_VENT, GC_FACE_VENT}, GC_TOP_STACK, {1.0f, 0.55f, 0.16f}, {1.0f, 0.58f, 0.20f}, 0.85f, 0.85f, EMIT_EMBERS, EMIT_SMOKE, EMIT_SMOKE},
			// Winter Coming: soft overcast, cold lamps on walls, warm steaming roof vents
			{0.95f, {0.97f, 1.0f, 1.03f}, -0.6f, 0.8f, 0.7f, 0.22f, 0.0f, 0.6f, 0, 25, 25, 0, {GC_FLOOR_GRATE, GC_FLOOR_GRATE}, {GC_FACE_LAMP, GC_FACE_LAMP}, GC_TOP_VENT, {1.0f, 0.88f, 0.70f}, {0.86f, 0.90f, 0.96f}, 0.0f, 0.45f, EMIT_NONE, EMIT_NONE, EMIT_STEAM},
			// Scrap Deck: dim yard, sodium lamps and blank screens, sparks from cut cables, steam from vents
			{0.88f, {1.0f, 0.98f, 0.95f}, 0.6f, 0.8f, 0.7f, 0.30f, 0.06f, 0.8f, 8, 35, 15, 0, {GC_FLOOR_A, GC_FLOOR_A}, {GC_FACE_LAMP, GC_FACE_SCREEN}, GC_TOP_VENT, {1.0f, 0.78f, 0.45f}, {1.0f, 0.76f, 0.42f}, 0.15f, 0.60f, EMIT_SPARKS, EMIT_NONE, EMIT_STEAM},
		};

		const float MAX_LIGHT = 1.35f;

		struct Glow
		{
			int place = ON_FLOOR;
			int cell = GC_POOL_ROUND; // glow_sprites atlas cell
			int x = 0, y = 0; // map cell (the wall for a face or a top)
			int face = -1; // ON_FACE: south, east, north, west (decor::DIR_X order)
			int rot = 0; // ON_FLOOR: quarter turns
			float z = 0; // ON_FACE: bottom of the glow band; ON_TOP: the wall height
			float poolX = 0, poolY = 0, poolRadius = 0, pool = 0; // light pool on the floor, pool = 0 none
			Colour colour = {1, 1, 1};
			int emit = EMIT_NONE;
			float phase = 0; // 0..1, flicker and emitter timing
		};

		// A particle emitter without a sprite (dust in the open)
		struct Emitter
		{
			float x, y, z;
			int kind;
			float phase;
		};

		struct Lights
		{
			std::vector<Glow> glows;
			std::vector<Emitter> emitters;
		};

		inline float unit(uint32_t h)
		{
			return (float)(h & 0xffffu) / 65535.0f;
		}

		// Where the look's glows and emitters go on this map. Salts 40-49, apart from MapDecor's.
		// floorGlows false (the pack has no glow_sprites art): no glows on the open floor, since a round placeholder
		// blob in the middle of a tile reads as a random bright spot with no source; wall and top glows still throw their
		// pools and emit, their sprites need the art (Map::renderGlows).
		inline Lights placeLights(const Grid& g, int look, bool floorGlows = true)
		{
			const LookLight& L = LOOK_LIGHTS[look >= 0 && look < LOOK_COUNT ? look : LOOK_FALLBACK];
			Lights out;
			for (int y = 0; y < g.h; ++y)
				for (int x = 0; x < g.w; ++x)
				{
					const int hh = g.at(x, y);
					const uint32_t seed = decor::contentSeed(g, x, y);
					if (!hh)
					{
						// floor glows and dust only in the open: no wall on any side
						bool open = true;
						for (int s = 0; s < 4; ++s)
							open = open && g.at(x + decor::DIR_X[s], y + decor::DIR_Y[s]) == 0;
						if (!open)
							continue;
						const uint32_t h = decor::cellHash(seed, x, y, 40);
						if (floorGlows && (int)(h % 1000) < L.floorPerMille)
						{
							Glow G;
							G.place = ON_FLOOR;
							G.cell = L.floorCells[(h >> 10) & 1];
							G.x = x, G.y = y;
							G.rot = (int)((h >> 12) & 3);
							G.poolX = x + 0.5f, G.poolY = y + 0.5f, G.poolRadius = 1.8f, G.pool = L.floorPool;
							G.colour = L.floorColour;
							G.emit = L.floorEmit;
							G.phase = unit(h >> 14);
							out.glows.push_back(G);
						}
						const uint32_t d = decor::cellHash(seed, x, y, 41);
						if ((int)(d % 1000) < L.dustPerMille)
							out.emitters.push_back({x + 0.5f, y + 0.5f, 0.1f, EMIT_DUST, unit(d >> 10)});
						continue;
					}
					if (hh == decor::BORDER)
						continue;
					// wall faces that look onto the floor: a vent low on the wall, a lamp or screen near its top
					for (int f = 0; f < 4; ++f)
					{
						const int fx = x + decor::DIR_X[f], fy = y + decor::DIR_Y[f];
						if (g.at(fx, fy) != 0)
							continue;
						const uint32_t h = decor::cellHash(seed, x, y, 42 + f);
						if ((int)(h % 1000) >= L.facePerMille)
							continue;
						Glow G;
						G.place = ON_FACE;
						G.cell = L.faceCells[(h >> 10) & 1];
						G.x = x, G.y = y, G.face = f;
						G.z = G.cell == GC_FACE_VENT ? 0.0f : (float)(hh > 1 ? hh - 1 : 0);
						G.poolX = x + 0.5f + decor::DIR_X[f] * 0.9f, G.poolY = y + 0.5f + decor::DIR_Y[f] * 0.9f;
						G.poolRadius = 2.2f, G.pool = L.facePool;
						G.colour = L.faceColour;
						G.emit = L.faceEmit;
						G.phase = unit(h >> 14);
						out.glows.push_back(G);
					}
					// wall tops: a roof vent or stack
					const uint32_t t = decor::cellHash(seed, x, y, 46);
					if ((int)(t % 1000) < L.topPerMille)
					{
						Glow G;
						G.place = ON_TOP;
						G.cell = L.topCell;
						G.x = x, G.y = y, G.z = (float)hh;
						G.colour = L.floorColour;
						G.emit = L.topEmit;
						G.phase = unit(t >> 14);
						out.glows.push_back(G);
					}
				}
			return out;
		}

		// Height a shadow or a light ray meets at cell (x, y): the border outside the map casts nothing
		inline int blockerHeight(const Grid& g, int x, int y)
		{
			const int h = g.at(x, y);
			return h == decor::BORDER ? 0 : h;
		}

		// Walks the cells a ray crosses, from (px, py) along the unit direction (dx, dy) for `length` cells. True when a wall
		// stands higher than the ray where the ray enters its cell; the ray starts at z0 and climbs `climb` a cell.
		inline bool rayBlocked(const Grid& g, float px, float py, float z0, float dx, float dy, float climb, float length)
		{
			int x = (int)std::floor(px), y = (int)std::floor(py);
			const int stepX = dx > 0 ? 1 : -1, stepY = dy > 0 ? 1 : -1;
			const float perX = dx != 0 ? std::fabs(1 / dx) : length, perY = dy != 0 ? std::fabs(1 / dy) : length;
			float nextX = dx != 0 ? (dx > 0 ? x + 1 - px : px - x) * perX : length;
			float nextY = dy != 0 ? (dy > 0 ? y + 1 - py : py - y) * perY : length;
			for (;;)
			{
				float t;
				if (nextX < nextY)
					t = nextX, nextX += perX, x += stepX;
				else
					t = nextY, nextY += perY, y += stepY;
				if (t >= length)
					return false;
				if ((float)blockerHeight(g, x, y) > z0 + t * climb)
					return true;
			}
		}

		// Point i of n spread evenly over a disc of radius 1
		inline void discPoint(int i, int n, float& x, float& y)
		{
			const float r = std::sqrt((i + 0.5f) / n), a = i * 2.39996323f; // the golden angle
			x = r * std::cos(a), y = r * std::sin(a);
		}

		const float TALLEST = 5; // a wall's shadow is no longer than one this tall casts
		const float SUN_SIZE = 0.13f; // half the sun's width at distance 1: a shadow gets softer away from its wall
		const int SUN_RAYS = 16;

		// Sun shadow at a point at height z0: 0 lit, 1 fully shaded, between where a wall hides a part of the sun.
		// `tallest` is the map's highest wall if known.
		inline float sunShadow(const Grid& g, const LookLight& L, float px, float py, float z0, float tallest = TALLEST)
		{
			if (L.shadow <= 0 || L.sunRun <= 0 || z0 >= tallest)
				return 0;
			int hidden = 0;
			for (int i = 0; i < SUN_RAYS; ++i)
			{
				float side, up;
				discPoint(i, SUN_RAYS, side, up);
				side *= SUN_SIZE, up *= SUN_SIZE;
				const float dx = L.sunX - L.sunY * side, dy = L.sunY + L.sunX * side;
				const float len = std::sqrt(dx * dx + dy * dy), run = L.sunRun * (1 + up);
				hidden += rayBlocked(g, px, py, z0, dx / len, dy / len, 1 / run, (tallest - z0) * run);
			}
			return (float)hidden / SUN_RAYS;
		}

		// Can a wall shade any point of cell (x, y)? Saves the rays in the open.
		inline bool sunBlockerNear(const Grid& g, const LookLight& L, int x, int y, float tallest)
		{
			const int z0 = blockerHeight(g, x, y);
			const int reach = (int)std::ceil((tallest - z0) * L.sunRun * (1 + SUN_SIZE));
			for (int j = -reach; j <= reach; ++j)
				for (int i = -reach; i <= reach; ++i)
					if (i * L.sunX + j * L.sunY > -1.5f && blockerHeight(g, x + i, y + j) > z0)
						return true;
			return false;
		}

		const float POOL_SOURCE = 0.2f; // radius of the light that throws a pool: softens the edge behind a wall corner
		const int POOL_RAYS = 8;

		// Part of a pool's light source a floor point sees past the walls, 0..1
		inline float poolVisible(const Grid& g, float poolX, float poolY, float px, float py)
		{
			int seen = 0;
			for (int i = 0; i < POOL_RAYS; ++i)
			{
				float ox, oy;
				discPoint(i, POOL_RAYS, ox, oy);
				const float dx = poolX + ox * POOL_SOURCE - px, dy = poolY + oy * POOL_SOURCE - py;
				const float len = std::sqrt(dx * dx + dy * dy);
				seen += len <= 0 || !rayBlocked(g, px, py, 0, dx / len, dy / len, 0, len);
			}
			return (float)seen / POOL_RAYS;
		}

		inline float shaftBand(const LookLight& L, float px, float py)
		{
			if (L.shafts <= 0)
				return 0;
			// bands across the sun direction, every 5.5 cells, a third of the period wide
			const float u = px * L.sunX + py * L.sunY;
			const float s = 0.5f + 0.5f * std::sin(u * 6.2831853f / 5.5f);
			const float b = (s - 0.62f) / 0.38f;
			return b <= 0 ? 0 : b * b * (3 - 2 * b);
		}

		// Cells x0 <= x < x1, y0 <= y < y1
		struct CellRect
		{
			int x0, y0, x1, y1;
			bool empty() const { return x0 >= x1 || y0 >= y1; }
		};

		// The cells whose light can differ after the walls changed from `before` to g: the changed cells and as far around
		// them as a shadow or a moved glow's pool reaches. All of them on a map of another size.
		inline CellRect relitCells(const Grid& before, const Grid& g)
		{
			if (before.w != g.w || before.h != g.h)
				return {0, 0, g.w, g.h};
			const int REACH = 6;
			CellRect r = {g.w, g.h, 0, 0};
			for (int y = 0; y < g.h; ++y)
				for (int x = 0; x < g.w; ++x)
					if (before.at(x, y) != g.at(x, y))
					{
						r.x0 = x - REACH < r.x0 ? x - REACH : r.x0, r.x1 = x + REACH + 1 > r.x1 ? x + REACH + 1 : r.x1;
						r.y0 = y - REACH < r.y0 ? y - REACH : r.y0, r.y1 = y + REACH + 1 > r.y1 ? y + REACH + 1 : r.y1;
					}
			r.x0 = r.x0 < 0 ? 0 : r.x0, r.y0 = r.y0 < 0 ? 0 : r.y0;
			r.x1 = r.x1 > g.w ? g.w : r.x1, r.y1 = r.y1 > g.h ? g.h : r.y1;
			return r;
		}

		// The light map of `cells`: `texelsPerCell` texels per cell, RGB floats row by row from the lowest y. A floor texel
		// holds the light on the floor; a wall texel the light on that wall's top.
		inline std::vector<float> bakeLight(const Grid& g, int look, const Lights& lights, int texelsPerCell, const CellRect& cells)
		{
			if (cells.empty())
				return {};
			const LookLight& L = LOOK_LIGHTS[look >= 0 && look < LOOK_COUNT ? look : LOOK_FALLBACK];
			const int T = texelsPerCell, W = (cells.x1 - cells.x0) * T, H = (cells.y1 - cells.y0) * T;
			float tallest = 0;
			for (const int h : g.heights)
				tallest = (float)h > tallest ? (float)h : tallest;
			tallest = tallest > TALLEST ? TALLEST : tallest;
			std::vector<float> light((size_t)W * H * 3);
			for (int cy = cells.y0; cy < cells.y1; ++cy)
				for (int cx = cells.x0; cx < cells.x1; ++cx)
				{
					const int z0 = blockerHeight(g, cx, cy);
					const bool shaded = sunBlockerNear(g, L, cx, cy, tallest);
					for (int v = 0; v < T; ++v)
						for (int u = 0; u < T; ++u)
						{
							const float px = cx + (u + 0.5f) / T, py = cy + (v + 0.5f) / T;
							const float shade = shaded ? sunShadow(g, L, px, py, (float)z0, tallest) : 0;
							float value = L.ambient * (1 - L.shadow * shade);
							if (!z0)
								value += L.shafts * shaftBand(L, px, py) * (1 - shade);
							float* o = &light[(((size_t)(cy - cells.y0) * T + v) * W + (size_t)(cx - cells.x0) * T + u) * 3];
							o[0] = value, o[1] = value, o[2] = value;
						}
				}
			// light pools: floor only, blocked by walls
			for (const Glow& G : lights.glows)
			{
				if (G.pool <= 0 || G.poolRadius <= 0)
					continue;
				const float left = G.poolX - cells.x0, low = G.poolY - cells.y0;
				const int x0 = (int)std::floor((left - G.poolRadius) * T), x1 = (int)std::ceil((left + G.poolRadius) * T);
				const int y0 = (int)std::floor((low - G.poolRadius) * T), y1 = (int)std::ceil((low + G.poolRadius) * T);
				for (int ty = y0 < 0 ? 0 : y0; ty < (y1 > H ? H : y1); ++ty)
					for (int tx = x0 < 0 ? 0 : x0; tx < (x1 > W ? W : x1); ++tx)
					{
						if (blockerHeight(g, cells.x0 + tx / T, cells.y0 + ty / T))
							continue;
						const float px = cells.x0 + tx / T + (tx % T + 0.5f) / T, py = cells.y0 + ty / T + (ty % T + 0.5f) / T;
						const float dx = px - G.poolX, dy = py - G.poolY;
						const float d = std::sqrt(dx * dx + dy * dy) / G.poolRadius;
						if (d >= 1)
							continue;
						const float f = (1 - d) * (1 - d) * G.pool * poolVisible(g, G.poolX, G.poolY, px, py);
						float* o = &light[((size_t)ty * W + tx) * 3];
						o[0] += G.colour.r * f, o[1] += G.colour.g * f, o[2] += G.colour.b * f;
					}
			}
			const float tint[3] = {L.tint.r, L.tint.g, L.tint.b};
			for (size_t i = 0; i < light.size(); ++i)
			{
				const float v = light[i] * tint[i % 3];
				light[i] = v < 0 ? 0 : (v > MAX_LIGHT ? MAX_LIGHT : v);
			}
			return light;
		}

		inline std::vector<float> bakeLight(const Grid& g, int look, const Lights& lights, int texelsPerCell)
		{
			return bakeLight(g, look, lights, texelsPerCell, {0, 0, g.w, g.h});
		}

		// Puts the baked light of `cells` into an RGBA picture `width` texels wide, halved for the modulate 2x blend
		inline void storeLight(const std::vector<float>& light, const CellRect& cells, int texelsPerCell, int width, std::vector<unsigned char>& texels)
		{
			const size_t T = (size_t)texelsPerCell, row = (size_t)(cells.x1 - cells.x0) * T * 3;
			for (size_t i = 0; i < light.size(); ++i)
			{
				const size_t x = (size_t)cells.x0 * T + i % row / 3, y = (size_t)cells.y0 * T + i / row;
				texels[(y * (size_t)width + x) * 4 + i % 3] = (unsigned char)std::lround(light[i] * 127.5f);
			}
		}

		// Glow sprite brightness at time t (seconds): a slow, small flicker so nothing flashes. Lava breathes, lamps
		// buzz a little.
		inline float flicker(const Glow& G, float t)
		{
			const float p = G.phase * 6.2831853f;
			const bool lava = G.cell == GC_FLOOR_A || G.cell == GC_FLOOR_B || G.cell == GC_FACE_VENT;
			const float slow = std::sin(t * (lava ? 0.9f : 2.3f) + p);
			const float fast = std::sin(t * (lava ? 2.1f : 7.7f) + p * 3.0f);
			return 0.84f + 0.10f * slow + 0.06f * slow * fast;
		}
	}
}

#endif
