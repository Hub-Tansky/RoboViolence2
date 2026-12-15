// ROBO-297: wall sprays, rare anarchist lines and wall marks painted on wall faces (map art round C, ADR ROBO-297). This
// file decides where they go; it knows nothing about OpenGL, so tests/test_map_sprays.cpp checks it. MapRender.cpp draws
// them: the line in the spray font, the paint from textures/effects/spray_paint and spray_wear, marks from spray_marks.
// Placement uses the map piece seeds (MapDecor.h, ADR ROBO-292), so every client sees the same sprays. Visual only: a spray
// lies on a wall face, where no player, flag or shot ever is.
#ifndef BV2_MAP_SPRAYS_H
#define BV2_MAP_SPRAYS_H

#include "FontCodes.h"
#include "MapDecor.h"
#include "MapOverrides.h"
#include "MapThemes.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace bv2
{
	namespace sprays
	{
		using decor::Grid;

		const char* const SPRAY_LINES = "main/sprays/lines.txt"; // content/sprays/lines.txt; the owner adds lines there
		const char* const SPRAY_FONT = "fonts/spray"; // Rubik Iso (OFL) in the art pack
		const char* const SPRAY_PAINT = "textures/effects/spray_paint"; // 4 x 2 of 256: overspray 0-1, drips 2-3, textures 4-7
		const char* const SPRAY_WEAR = "textures/effects/spray_wear"; // 256, tiles: multiplied into the letters
		const char* const SPRAY_MARKS = "textures/effects/spray_marks"; // 4 x 4 of 256: wall marks 0-8

		const int FACES_PER_SPRAY = 40; // at most 1 spray per this many wall faces of the map
		const int MARK_COUNT = decor::SPRAY_MARK_COUNT; // wall marks in spray_marks (4 x 4 atlas, cells 0-8)
		const int MARK_VALUE = decor::SPRAY_MARK_VALUE; // a spray override's value: a line index, or MARK_VALUE + a mark
		const float TEXT_H = 0.3f; // the font's em on the wall, in cells
		const float ROW_GAP = 0.06f; // between the rows of a two-row line
		const float MARGIN = 0.15f; // clear wall left and right of a line
		const float MARK_SIZE = 0.7f; // side of a mark
		const float MIN_GAP = 4; // cells between the middles of two auto sprays

		// Paint tints (ADR ROBO-297): neutral, under the map art's chroma limit, never team red or blue
		enum Tint
		{
			TINT_OFF_WHITE = 0, // #D8D2C4
			TINT_MUSTARD, // #B3A266
			TINT_BLACK, // #1A1A1A
			TINT_COUNT
		};
		const float TINT_RGB[TINT_COUNT][3] = {{0xD8 / 255.f, 0xD2 / 255.f, 0xC4 / 255.f},
											   {0xB3 / 255.f, 0xA2 / 255.f, 0x66 / 255.f},
											   {0x1A / 255.f, 0x1A / 255.f, 0x1A / 255.f}};
		// Tints a look may use (bit per Tint): black vanished on the dark and shadowed faces of the other looks in the owner's
		// retest (rv2-docs map-art-round-c REPORT.md)
		const int LOOK_TINTS[LOOK_COUNT] = {7, 3, 3, 3};

		// Spray paint atlas cells (4 x 2 of 256, from 0, top row first)
		const int PAINT_OVERSPRAY = 0; // 0 light, 1 heavy: behind the letters, tiles left to right
		const int PAINT_DRIPS = 2; // 2 drips, 3 few drips: hang from the letters, tile left to right

		// The owner's list: one line per row; blank rows and rows starting with # skipped; ends trimmed, the rest kept as
		// written (UTF-8, inner double spaces)
		inline std::vector<std::string> parseLines(const std::string& text)
		{
			std::vector<std::string> out;
			size_t i = 0;
			while (i <= text.size())
			{
				size_t e = text.find('\n', i);
				if (e == std::string::npos)
					e = text.size();
				std::string l = text.substr(i, e - i);
				const size_t a = l.find_first_not_of(" \t\r");
				const size_t b = l.find_last_not_of(" \t\r");
				l = a == std::string::npos ? std::string() : l.substr(a, b - a + 1);
				if (!l.empty() && l[0] != '#')
					out.push_back(l);
				i = e + 1;
			}
			return out;
		}

		// " / " in a line breaks the spray into rows
		inline std::vector<std::string> rows(const std::string& line)
		{
			std::vector<std::string> out;
			size_t i = 0;
			for (;;)
			{
				const size_t e = line.find(" / ", i);
				out.push_back(line.substr(i, e == std::string::npos ? std::string::npos : e - i));
				if (e == std::string::npos)
					return out;
				i = e + 3;
			}
		}

		// The font table (FontCodes.h) has no typographic quotes: ‘ ’ draw as the plain apostrophe
		inline std::string plainQuotes(std::string s)
		{
			for (size_t i = 0; i + 2 < s.size(); ++i)
				if ((unsigned char)s[i] == 0xE2 && (unsigned char)s[i + 1] == 0x80 &&
					((unsigned char)s[i + 2] == 0x98 || (unsigned char)s[i + 2] == 0x99))
					s.replace(i, 3, "'");
			return s;
		}

		// A row as font bytes (FontCodes.h): UTF-8 decoded, typographic quotes made plain, a character the font table lacks
		// drawn as '?'
		inline std::string fontBytes(const std::string& row)
		{
			const std::string s = plainQuotes(row);
			std::string out;
			for (size_t i = 0; i < s.size();)
			{
				const unsigned char b = (unsigned char)s[i];
				const int len = b < 0x80 ? 1 : (b >> 5) == 6 ? 2
										   : (b >> 4) == 14	 ? 3
										   : (b >> 3) == 30	 ? 4
															 : 1;
				unsigned int c = len == 1 ? b : len == 2 ? (b & 0x1fu)
											: len == 3	 ? (b & 0x0fu)
														 : (b & 0x07u);
				for (int k = 1; k < len && i + k < s.size(); ++k)
					c = (c << 6) | ((unsigned char)s[i + k] & 0x3fu);
				const int f = c < 32 ? -1 : bv2::fontByteFor(c);
				out += f < 0 ? '?' : (char)f;
				i += (size_t)len;
			}
			return out;
		}

		// A straight stretch of wall faces: same face direction, same wall height, same height in front
		struct Run
		{
			int x = 0, y = 0; // first cell, at the viewer's left as one stands in front of the face
			int face = 0; // 0 south, 1 east, 2 north, 3 west (MapDecor.h DIR_X / DIR_Y)
			int length = 1; // cells, toward the viewer's right: direction (face + 1) & 3
			int z0 = 0, z = 1; // the face's foot (the height in front) and top
		};

		inline std::vector<Run> faceRuns(const Grid& g)
		{
			std::vector<Run> out;
			// (x, y) shows face f with this wall height and this height in front
			auto shows = [&](int x, int y, int f, int hh, int front)
			{
				const int h = g.at(x, y);
				return h == hh && g.at(x + decor::DIR_X[f], y + decor::DIR_Y[f]) == front;
			};
			for (int y = 0; y < g.h; ++y)
				for (int x = 0; x < g.w; ++x)
				{
					const int hh = g.at(x, y);
					if (hh <= 0 || hh == decor::BORDER)
						continue;
					for (int f = 0; f < 4; ++f)
					{
						const int front = g.at(x + decor::DIR_X[f], y + decor::DIR_Y[f]);
						if (front >= hh)
							continue;
						const int r = (f + 1) & 3, rx = decor::DIR_X[r], ry = decor::DIR_Y[r];
						if (shows(x - rx, y - ry, f, hh, front))
							continue; // not the run's first cell
						Run R;
						R.x = x, R.y = y, R.face = f, R.z0 = front, R.z = hh;
						while (shows(x + rx * R.length, y + ry * R.length, f, hh, front))
							++R.length;
						out.push_back(R);
					}
				}
			return out;
		}

		struct Spray
		{
			int x = 0, y = 0; // the run's first cell
			int face = 0;
			float runLength = 1; // cells in the run
			float start = 0, length = 1; // the stretch of the run the spray covers, in cells from the run's first cell
			int z0 = 0, z = 1; // the face's foot and top
			int line = -1; // index in the list, or -1
			int split = -1; // a long one-row line broken into two rows at this space (sprayRows), or -1
			int mark = -1; // spray_marks cell, or -1
			int tint = TINT_OFF_WHITE;
			int overspray = PAINT_OVERSPRAY; // paint cell behind the letters
			int drips = PAINT_DRIPS; // paint cell under them
			bool override = false; // the map maker's (ROBO-298)
		};

		// The middle of a spray on the map, in cells (x, y of the run's first cell plus the way along the run)
		inline std::pair<float, float> sprayCentre(const Spray& S)
		{
			const int r = (S.face + 1) & 3;
			const float k = S.start + S.length / 2;
			return {(float)S.x + 0.5f + decor::DIR_X[r] * (k - 0.5f) + decor::DIR_X[S.face] * 0.5f,
					(float)S.y + 0.5f + decor::DIR_Y[r] * (k - 0.5f) + decor::DIR_Y[S.face] * 0.5f};
		}

		// Width of one row of text on the wall, in cells, as the spray font draws it (the renderer measures it)
		using WidthOf = std::function<float(const std::string& row)>;

		// The rows a spray draws: the line's own " / " rows, or, with split > 0, a one-row line broken at that space
		inline std::vector<std::string> sprayRows(const std::string& line, int split)
		{
			if (split > 0 && split < (int)line.size() && line[(size_t)split] == ' ' && line.find(" / ") == std::string::npos)
				return {line.substr(0, (size_t)split), line.substr(line.find_first_not_of(' ', (size_t)split))}; // no space left over at the start of row 2
			return rows(line);
		}

		// The space nearest the middle of a one-row line, or -1
		inline int middleSpace(const std::string& line)
		{
			if (line.find(" / ") != std::string::npos)
				return -1;
			int best = -1;
			for (int i = 1; i + 1 < (int)line.size(); ++i)
				if (line[(size_t)i] == ' ' && line[(size_t)i - 1] != ' ' &&
					(best < 0 || std::abs(2 * i - (int)line.size()) < std::abs(2 * best - (int)line.size())))
					best = i;
			return best;
		}

		inline float rowsWidth(const std::vector<std::string>& rs, const WidthOf& width)
		{
			float w = 0;
			for (const std::string& r : rs)
				w = std::max(w, width(plainQuotes(r)));
			return w;
		}

		inline float lineWidth(const std::string& line, const WidthOf& width, int split = -1)
		{
			return rowsWidth(sprayRows(line, split), width);
		}

		inline float rowsHeight(size_t n)
		{
			return (float)n * TEXT_H + ((float)n - 1) * ROW_GAP;
		}

		// Where the sprays go on this map. Salts 60-69, apart from MapDecor's, MapLight's and MapProps' (50-59).
		// A spray override (ROBO-298, OV_SPRAY) on a wall cell wins: OV_NONE clears the sprays on the cell's faces, a line
		// index or MARK_VALUE + a mark sprays it on the cell's first face (south, east, north, west), and the auto sprays
		// skip a line an override shows.
		inline std::vector<Spray> placeSprays(const Grid& g, int look, const std::vector<std::string>& lines, const WidthOf& width,
											  const decor::Overrides& ov = decor::Overrides())
		{
			look = look >= 0 && look < LOOK_COUNT ? look : LOOK_FALLBACK;
			std::vector<Spray> out;
			const std::vector<Run> runs = faceRuns(g);
			int faces = 0;
			for (const Run& R : runs)
				faces += R.length;
			const int nLines = (int)lines.size();

			auto top = [&](int x, int y)
			{
				const int h = g.at(x, y);
				return h > 0 && h != decor::BORDER;
			};
			auto onRun = [](const Run& R, int x, int y)
			{
				const int r = (R.face + 1) & 3;
				for (int k = 0; k < R.length; ++k)
					if (R.x + decor::DIR_X[r] * k == x && R.y + decor::DIR_Y[r] * k == y)
						return k;
				return -1;
			};
			auto tintOf = [&](uint32_t h)
			{
				int allowed[TINT_COUNT], n = 0;
				for (int t = 0; t < TINT_COUNT; ++t)
					if (LOOK_TINTS[look] >> t & 1)
						allowed[n++] = t;
				return allowed[h % (uint32_t)n];
			};
			auto paint = [&](Spray& S, const Run& R, uint32_t h)
			{
				S.x = R.x, S.y = R.y, S.face = R.face, S.z0 = R.z0, S.z = R.z;
				S.runLength = (float)R.length;
				S.tint = tintOf(h >> 20);
				S.overspray = PAINT_OVERSPRAY + (int)((h >> 23) & 1);
				S.drips = PAINT_DRIPS + (int)((h >> 24) & 1);
			};

			// overrides first: cells they name lose their auto sprays
			std::vector<char> taken(runs.size(), 0), lineUsed((size_t)nLines, 0);
			for (const auto& e : ov.cells)
			{
				const int x = std::get<0>(e.first), y = std::get<1>(e.first), v = e.second;
				if (std::get<2>(e.first) != decor::OV_SPRAY || !top(x, y))
					continue;
				const bool isLine = v >= 0 && v < nLines, isMark = v >= MARK_VALUE && v < MARK_VALUE + MARK_COUNT;
				if (v != decor::OV_NONE && !isLine && !isMark)
					continue;
				bool first = true;
				for (size_t i = 0; i < runs.size(); ++i)
				{
					const int k = onRun(runs[i], x, y);
					if (k < 0)
						continue;
					taken[i] = 1;
					if (v == decor::OV_NONE || !first || runs[i].z - runs[i].z0 < 1)
						continue;
					first = false;
					Spray S;
					paint(S, runs[i], decor::cellHash(decor::contentSeed(g, x, y), x, y, 61));
					S.override = true;
					if (isLine)
					{
						// from this cell on; a line longer than the rest of the run is drawn smaller (MapRender.cpp)
						S.line = v, lineUsed[(size_t)v] = 1;
						S.start = (float)k;
						S.length = std::max(1.0f, std::min(S.runLength - S.start, lineWidth(lines[(size_t)v], width) + 2 * MARGIN));
					}
					else
						S.mark = v - MARK_VALUE, S.start = (float)k, S.length = 1;
					out.push_back(S);
				}
			}

			// the auto sprays: candidate runs in the order of their own hash, so a run's chance comes from the wall around it
			std::vector<std::pair<uint32_t, size_t>> order;
			for (size_t i = 0; i < runs.size(); ++i)
				if (!taken[i] && runs[i].z - runs[i].z0 >= 1)
					order.push_back({decor::cellHash(decor::contentSeed(g, runs[i].x, runs[i].y), runs[i].x, runs[i].y, 60 + runs[i].face), i});
			std::sort(order.begin(), order.end());

			// lines in an order drawn from the whole map, so no line repeats and every map gets its own
			uint32_t mapSeed = 2166136261u;
			for (int h : g.heights)
				mapSeed = (mapSeed ^ (uint32_t)h) * 16777619u;
			std::vector<std::pair<uint32_t, int>> lineOrder;
			for (int l = 0; l < nLines; ++l)
				if (!lineUsed[(size_t)l])
					lineOrder.push_back({decor::cellHash(mapSeed, l, 0, 62), l});
			std::sort(lineOrder.begin(), lineOrder.end());

			// lines first, on runs in hash order where one fits, then marks; every auto spray keeps MIN_GAP from the rest
			const int budget = faces / FACES_PER_SPRAY;
			auto clear = [&](const Spray& S)
			{
				const auto c = sprayCentre(S);
				for (const Spray& o : out)
				{
					const auto d = sprayCentre(o);
					if (std::hypot(c.first - d.first, c.second - d.second) < MIN_GAP)
						return false;
				}
				return true;
			};
			std::vector<char> used(order.size(), 0);
			int placed = 0;
			const int lineBudget = (2 * budget + 2) / 3; // about two lines per mark
			for (size_t oi = 0; oi < order.size() && placed < lineBudget && !lineOrder.empty(); ++oi)
			{
				const Run& R = runs[order[oi].second];
				const uint32_t h = order[oi].first;
				const float faceH = (float)(R.z - R.z0);
				for (auto it = lineOrder.begin(); it != lineOrder.end(); ++it)
				{
					const std::string& l = lines[(size_t)it->second];
					// as written, else broken in two at its middle space (short runs are the common ones)
					int split = -1;
					float w = lineWidth(l, width) + 2 * MARGIN;
					if (w > R.length && middleSpace(l) > 0)
						split = middleSpace(l), w = lineWidth(l, width, split) + 2 * MARGIN;
					if (w > R.length || rowsHeight(sprayRows(l, split).size()) > faceH * 0.8f)
						continue;
					Spray S;
					paint(S, R, h);
					S.line = it->second;
					S.split = split;
					S.length = w;
					S.start = (R.length - w) * (float)((h >> 12) & 255) / 255.0f;
					if (clear(S))
					{
						out.push_back(S);
						lineOrder.erase(it);
						used[oi] = 1;
						++placed;
					}
					break; // the first line that fits; a run too close to another spray gets none
				}
			}
			// marks fill the rest of the budget, at most half as many as the lines (all of it when there is no list)
			const int marks = nLines > 0 ? placed / 2 : budget;
			int nextMark = (int)(mapSeed % MARK_COUNT);
			for (size_t oi = 0, m = 0; oi < order.size() && placed < budget && (int)m < marks; ++oi)
			{
				if (used[oi])
					continue;
				const Run& R = runs[order[oi].second];
				const uint32_t h = order[oi].first;
				Spray S;
				paint(S, R, h);
				S.mark = nextMark;
				S.length = 1;
				S.start = (float)((h >> 12) % (uint32_t)R.length);
				if (!clear(S))
					continue;
				out.push_back(S);
				nextMark = (nextMark + 1) % MARK_COUNT;
				++placed, ++m;
			}
			return out;
		}
	}
}

#endif
