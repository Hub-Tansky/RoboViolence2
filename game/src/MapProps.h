// ROBO-296: wall-top props (pipes, cables, vents, scrap) from the look's wall_props atlas (map art round B, ROBO-294).
// This file decides where they go; it knows nothing about OpenGL, so tests/test_map_props.cpp checks it. MapRender.cpp
// draws them on the wall tops. Placement uses the map piece seeds (MapDecor.h, ADR ROBO-292): every client sees the
// same props; editing a cell moves the loose props next to it and the runs on the wall it belongs to. Props are visual only: each one lies inside the top
// of its wall cell, where no player, flag or shot ever is.
#ifndef BV2_MAP_PROPS_H
#define BV2_MAP_PROPS_H

#include "MapDecor.h"
#include "MapOverrides.h"
#include "MapThemes.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace bv2
{
	namespace props
	{
		using decor::Grid;

		const char* const WALL_PROPS = "wall_props"; // in textures/themes/<look>/, 4 x 4 RGBA, shadow toward lower right

		// Cells of the wall_props atlas (4 x 4, from 0, top row first), the same roles in every look
		enum PropCell
		{
			PC_PIPE_RUN = 0, // tiles left to right
			PC_CABLE_RUN, // tiles left to right
			PC_PIPE_END, // closes a pipe run coming in from the left
			PC_CABLE_END, // closes a cable run coming in from the left
			PC_LOOSE_FIRST = 4, // 4 vent box, 5 stack, 6 valve, 7 hatch, 8-15 look-specific loose props
			PC_COUNT = 16
		};

		// Per look: how often a straight wall run carries a pipe or cable, and how often a free wall top gets a loose
		// prop, in 1/1000. Tuned so about 10-15 % of wall tops carry something (ROBO-289 grill).
		struct LookProps
		{
			int runPerMille;
			int loosePerMille;
			unsigned hiddenCells; // bit per loose cell the game never shows; its wall top stays plain (ROBO-476)
		};

		const LookProps LOOK_PROPS[LOOK_COUNT] = {
			{150, 70, 0}, // Wasteland: sandbags, rubble, jerrycans
			{200, 60, 0}, // Foundry: pipes everywhere, scrap metal
			{120, 80, 1u << 9 | 1u << 11 | 1u << 14}, // Winter Coming: shovel, ice; hidden: snowdrift, lashed crate, sandbags
			{160, 80, 1u << 5}, // Scrap Deck: tyres, doors, drums; hidden: the exhaust pipe (its smoke goes with it: ROBO-311)
		};

		inline const LookProps& lookProps(int look)
		{
			return LOOK_PROPS[look >= 0 && look < LOOK_COUNT ? look : LOOK_FALLBACK];
		}

		// MapOverrides.h cycles prop overrides over cells 4 .. 15 and checks decal cells against a 4 x 4 atlas
		static_assert(PC_LOOSE_FIRST == 4 && PC_COUNT == 16, "update overrideChoices in MapOverrides.h");

		const int RUN_MIN = 3; // a run needs this many cells of one straight wall of one height
		const int RUN_MAX = 6;

		struct Prop
		{
			int x = 0, y = 0; // the wall cell
			int z = 1; // its height: the prop lies on top
			int cell = 0; // wall_props atlas cell
			int rot = 0; // quarter turns (decor::rotateUV): 0 along x, 1 along y (art left to right = south to north)
			bool mirror = false; // u flipped in the art's frame, after the turn: a run's starting end cap
			float size = 1; // side of the quad, centred on the cell
		};

		// Where a cell's art goes across its run (the art frame's v, in cell units): the quad covers [offset, offset +
		// scale]. A run cell keeps scale 1; an end cap is moved and stretched so its pipe or cables meet the run's.
		struct CellFit
		{
			float offset = 0;
			float scale = 1;
		};

		// Runs and their caps are drawn up to their cells' left and right edges, where a filtered sample blends in the
		// neighbouring atlas cell: a thin line beside the joint that flickers as the camera moves (ROBO-399). So they sample
		// half a texel of the smallest mipmap level they use inside the edge.
		const int RUN_MAX_LEVEL = 2;
		const float RUN_INSET = 0.5f * (1 << RUN_MAX_LEVEL) / 256; // cells are 256 px; smaller ones bring the line back

		// Where across its atlas cell the art is sampled for a point u (0..1) along the quad
		inline float artU(int cell, float u)
		{
			return cell < PC_LOOSE_FIRST ? RUN_INSET + u * (1 - 2 * RUN_INSET) : u;
		}

		// Alpha (0-255) of pixel (x, y) of an atlas cell, x left to right, y bottom to top, both 0..cellPx-1
		using AlphaAt = std::function<int(int cell, int x, int y)>;

		// The art does not promise that an end cap's pipe enters at the height and thickness of the run's (pack 14
		// does not: owner playtest of ROBO-296). This measures both at the cell's left edge, fits the cap onto the run,
		// and centres the run and its caps across the cell together so they stay on the wall top. Cells it can't
		// measure keep the identity fit.
		inline void fitRuns(int cellPx, const AlphaAt& alpha, CellFit fit[PC_COUNT])
		{
			for (int c = 0; c < PC_COUNT; ++c)
				fit[c] = CellFit();
			if (cellPx < 8)
				return;
			// rows [lo, hi) with an opaque pixel in columns [x0, x1); false when none
			auto span = [&](int cell, int x0, int x1, int& lo, int& hi)
			{
				lo = cellPx, hi = 0;
				for (int y = 0; y < cellPx; ++y)
					for (int x = x0; x < x1; ++x)
						if (alpha(cell, x, y) > 128)
						{
							lo = std::min(lo, y), hi = std::max(hi, y + 1);
							break;
						}
				return hi - lo >= 2;
			};
			const int edge = std::max(2, cellPx / 32); // the strip where the run enters: a few pixels in from the left
			for (int kind = 0; kind < 2; ++kind)
			{
				const int run = PC_PIPE_RUN + kind, cap = PC_PIPE_END + kind;
				int r0, r1, c0, c1, q0, q1, k0, k1;
				if (!span(run, 1, 1 + edge, r0, r1) || !span(cap, 1, 1 + edge, c0, c1) || !span(run, 0, cellPx, q0, q1) ||
					!span(cap, 0, cellPx, k0, k1))
					continue;
				const float sc = float(r1 - r0) / float(c1 - c0); // cap art pixels to run pixels
				if (sc < 0.5f || sc > 2.0f)
					continue; // not a cap for this run: leave it as drawn
				const float g0 = r0 - c0 * sc; // where the cap's bottom row lands, run pixels
				const float u0 = std::min<float>(q0, g0 + k0 * sc), u1 = std::max<float>(q1, g0 + k1 * sc);
				const float shift = (cellPx - u0 - u1) / 2; // centre what the run and its caps draw
				fit[run].offset = shift / cellPx;
				fit[cap].offset = (g0 + shift) / cellPx;
				fit[cap].scale = sc;
			}
		}

		// ROBO-311: Scrap Deck's cell 5 is an overhead exhaust pipe; the client draws a looping smoke sprite over its opening
		// from this atlas (8 x 4 frames of 128 px, top row first, straight alpha, 16 fps). Optional: without it the pipe stays
		// static.
		const char* const EXHAUST_SMOKE = "textures/effects/exhaust_smoke_atlas";
		const int PC_EXHAUST = 5; // the stack cell, an exhaust pipe in Scrap Deck
		const int SMOKE_COLS = 8, SMOKE_ROWS = 4, SMOKE_FRAMES = SMOKE_COLS * SMOKE_ROWS;
		const float SMOKE_FPS = 16;
		const float SMOKE_SIZE = 0.57f; // side of the smoke quad over the prop's side: the art's pipe-to-smoke ratio

		inline bool smokes(int look, const Prop& P)
		{
			return look == LOOK_SCRAP_DECK && P.cell == PC_EXHAUST;
		}

		// the frame at visual time t (seconds); a stable per-cell offset keeps pipes out of step
		inline int smokeFrame(float t, int x, int y)
		{
			const int base = t > 0 ? (int)std::floor(t * SMOKE_FPS) % SMOKE_FRAMES : 0;
			return (base + (int)(decor::cellHash(0, x, y, 59) % SMOKE_FRAMES)) % SMOKE_FRAMES; // salt 59, seed 0: edits keep it
		}

		// uv of a point (u, v) in a frame (v up); PNG rows load bottom first, so the top row is v near 1
		inline void smokeUV(int frame, float u, float v, float out[2])
		{
			out[0] = ((frame % SMOKE_COLS) + u) / SMOKE_COLS;
			out[1] = 1.0f - ((frame / SMOKE_COLS) + 1 - v) / SMOKE_ROWS;
		}

		// Where the look's props go on this map. Salts 50-59, apart from MapDecor's and MapLight's (59: smoke phase).
		// A prop override (ROBO-298) replaces whatever the cell got: a loose prop of its choice, or none. Hidden cells are
		// dropped last, never re-picked, so the other props keep their places (ADR ROBO-476).
		inline std::vector<Prop> placeProps(const Grid& g, int look, const decor::Overrides& ov = decor::Overrides())
		{
			const LookProps& L = lookProps(look);
			std::vector<Prop> out;
			std::vector<char> used((size_t)g.w * (size_t)g.h, 0);
			auto top = [&](int x, int y)
			{
				const int h = g.at(x, y);
				return h > 0 && h != decor::BORDER ? h : 0;
			};

			// runs first: along x (axis 0) then along y (axis 1), on straight walls of one height
			for (int axis = 0; axis < 2; ++axis)
			{
				const int outer = axis == 0 ? g.h : g.w, inner = axis == 0 ? g.w : g.h;
				for (int o = 0; o < outer; ++o)
				{
					int i = 0;
					while (i < inner)
					{
						const int x0 = axis == 0 ? i : o, y0 = axis == 0 ? o : i;
						const int h = top(x0, y0);
						int n = 1;
						while (h && i + n < inner && top(axis == 0 ? i + n : o, axis == 0 ? o : i + n) == h)
							++n;
						if (h && n >= RUN_MIN)
						{
							const uint32_t r = decor::cellHash(decor::contentSeed(g, x0, y0), x0, y0, 50 + axis);
							if ((int)(r % 1000) < L.runPerMille)
							{
								const int len = std::min(n, RUN_MIN + (int)((r >> 10) % (RUN_MAX - RUN_MIN + 1)));
								const int start = i + (int)((r >> 13) % (uint32_t)(n - len + 1));
								const int kind = (int)((r >> 17) & 1); // 0 pipe, 1 cable
								bool free = true;
								for (int k = 0; k < len; ++k)
								{
									const int x = axis == 0 ? start + k : o, y = axis == 0 ? o : start + k;
									free = free && !used[(size_t)y * g.w + x];
								}
								for (int k = 0; free && k < len; ++k)
								{
									Prop P;
									P.x = axis == 0 ? start + k : o, P.y = axis == 0 ? o : start + k;
									P.z = h;
									P.rot = axis;
									P.cell = k == 0 || k == len - 1 ? PC_PIPE_END + kind : PC_PIPE_RUN + kind;
									P.mirror = k == 0; // the end cap at the start faces the other way
									used[(size_t)P.y * g.w + P.x] = 1;
									out.push_back(P);
								}
							}
						}
						i += n;
					}
				}
			}

			// loose props on the wall tops left
			for (int y = 0; y < g.h; ++y)
				for (int x = 0; x < g.w; ++x)
				{
					const int h = top(x, y);
					if (!h || used[(size_t)y * g.w + x])
						continue;
					const uint32_t r = decor::cellHash(decor::contentSeed(g, x, y), x, y, 52);
					if ((int)(r % 1000) >= L.loosePerMille)
						continue;
					Prop P;
					P.x = x, P.y = y, P.z = h;
					P.cell = PC_LOOSE_FIRST + (int)((r >> 10) % (PC_COUNT - PC_LOOSE_FIRST));
					P.size = 0.8f; // loose props keep their shadow direction: no turn, no mirror
					out.push_back(P);
				}

			int v;
			out.erase(std::remove_if(out.begin(), out.end(), [&](const Prop& P)
									 { return ov.get(P.x, P.y, decor::OV_PROP, v); }),
					  out.end());
			for (const auto& e : ov.cells)
			{
				const int x = std::get<0>(e.first), y = std::get<1>(e.first);
				if (std::get<2>(e.first) != decor::OV_PROP || e.second < PC_LOOSE_FIRST || e.second >= PC_COUNT || !top(x, y))
					continue;
				Prop P;
				P.x = x, P.y = y, P.z = top(x, y);
				P.cell = e.second;
				P.size = 0.8f;
				out.push_back(P);
			}
			out.erase(std::remove_if(out.begin(), out.end(), [&](const Prop& P)
									 { return (L.hiddenCells >> P.cell) & 1; }),
					  out.end());
			return out;
		}
	}
}

#endif
