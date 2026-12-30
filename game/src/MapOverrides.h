// ROBO-298: decoration overrides, the map maker's own pick for one cell that replaces the automatic one (MapDecor.h,
// MapProps.h; ADR ROBO-289). Saved in the decoration section of a .bvm (MAP_VERSION 20203, Editor.cpp, Map.cpp); a map
// without the section looks as the automatic picks make it. Visual only: the server reads and ignores them.
#ifndef BV2_MAP_OVERRIDES_H
#define BV2_MAP_OVERRIDES_H

#include "MapDecor.h"

#include <map>
#include <tuple>
#include <vector>

namespace bv2
{
	namespace decor
	{
		// What an override replaces; the numbers are saved in the map, so never renumber
		enum OverrideKind
		{
			OV_FLOOR_PLATE = 0, // floor plate variant, 0 .. plate count - 1
			OV_FLOOR_DECAL, // one loose floor decal (atlas cell), or OV_NONE for a clean floor
			OV_WALL_TOP, // TopBase of the wall top
			OV_WALL_SIDE, // SidePiece of the run faces (plain, panel A, panel B); corners and ends stay
			OV_PROP, // wall_props atlas cell of a loose prop on the wall top, or OV_NONE
			OV_SPRAY, // wall spray (ROBO-297, MapSprays.h): a line index of the spray list, 1000 + a wall mark, or OV_NONE
			OV_KIND_COUNT
		};
		const int OV_NONE = -1;

		struct Overrides
		{
			std::map<std::tuple<int, int, int>, int> cells; // (x, y, kind) -> value

			bool get(int x, int y, int kind, int& value) const
			{
				const auto it = cells.find(std::make_tuple(x, y, kind));
				if (it == cells.end())
					return false;
				value = it->second;
				return true;
			}
			void set(int x, int y, int kind, int value) { cells[std::make_tuple(x, y, kind)] = value; }
			void clear(int x, int y, int kind) { cells.erase(std::make_tuple(x, y, kind)); }
			void clearCell(int x, int y)
			{
				for (int k = 0; k < OV_KIND_COUNT; ++k)
					clear(x, y, k);
			}
		};

		// The editor inserts (delta 1) or removes (delta -1) row or column `at` along axis 0 (x) or 1 (y): overrides move
		// with their cells, and a removed line's go with it
		inline void shiftOverrides(Overrides& o, int axis, int at, int delta)
		{
			std::map<std::tuple<int, int, int>, int> moved;
			for (const auto& e : o.cells)
			{
				int c[2] = {std::get<0>(e.first), std::get<1>(e.first)};
				if (delta < 0 && c[axis] == at)
					continue;
				if (c[axis] >= at)
					c[axis] += delta;
				moved[std::make_tuple(c[0], c[1], std::get<2>(e.first))] = e.second;
			}
			o.cells.swap(moved);
		}

		const int SPRAY_MARK_VALUE = 1000, SPRAY_MARK_COUNT = 9; // MapSprays.h MARK_VALUE, MARK_COUNT

		// The choices the editor cycles through for a kind, in order; past the last one the cell goes back to auto.
		// hiddenProps: the look's props::LookProps::hiddenCells, which it does not offer
		inline std::vector<int> overrideChoices(int kind, int plateCount, int sprayLines = 0, unsigned hiddenProps = 0)
		{
			std::vector<int> c;
			switch (kind)
			{
				case OV_FLOOR_PLATE:
					for (int i = 0; i < plateCount; ++i)
						c.push_back(i);
					break;
				case OV_FLOOR_DECAL:
					c.push_back(OV_NONE);
					for (int i = 0; i < LOOSE_DECAL_COUNT; ++i)
						c.push_back(LOOSE_DECALS[i]);
					break;
				case OV_WALL_TOP:
					c = {BASE_FILL_A, BASE_FILL_B, BASE_PILLAR};
					break;
				case OV_WALL_SIDE:
					c = {SIDE_PLAIN, SIDE_PANEL_A, SIDE_PANEL_B};
					break;
				case OV_PROP:
					c.push_back(OV_NONE);
					for (int i = 4; i < 16; ++i) // props::PC_LOOSE_FIRST .. PC_COUNT - 1
						if (!((hiddenProps >> i) & 1))
							c.push_back(i);
					break;
				case OV_SPRAY:
					c.push_back(OV_NONE);
					for (int i = 0; i < sprayLines; ++i)
						c.push_back(i);
					for (int i = 0; i < SPRAY_MARK_COUNT; ++i)
						c.push_back(SPRAY_MARK_VALUE + i);
					break;
			}
			return c;
		}

		// Next step of the editor's cycle for (x, y, kind): auto -> first choice -> ... -> last choice -> auto
		inline void cycleOverride(Overrides& o, int x, int y, int kind, int plateCount, int sprayLines = 0,
								  unsigned hiddenProps = 0)
		{
			const std::vector<int> c = overrideChoices(kind, plateCount, sprayLines, hiddenProps);
			int v;
			size_t next = 0;
			if (o.get(x, y, kind, v))
			{
				next = c.size();
				for (size_t i = 0; i < c.size(); ++i)
					if (c[i] == v)
						next = i + 1;
			}
			if (next < c.size())
				o.set(x, y, kind, c[next]);
			else
				o.clear(x, y, kind);
		}

		inline void applyFloor(FloorPick& f, const Overrides& o, int x, int y, int plateCount)
		{
			int v;
			if (o.get(x, y, OV_FLOOR_PLATE, v) && v >= 0 && v < plateCount)
				f.plate = v;
			if (o.get(x, y, OV_FLOOR_DECAL, v) && v >= OV_NONE && v < 16) // the 4 x 4 decal atlas
			{
				const int8_t rot = f.decals[0].rot;
				for (Decal& d : f.decals)
					d = Decal();
				f.decals[0].cell = (int8_t)v;
				f.decals[0].rot = rot;
			}
		}

		inline void applyWall(WallPick& w, const Overrides& o, int x, int y)
		{
			int v;
			if (o.get(x, y, OV_WALL_TOP, v) && v >= BASE_FILL_A && v <= BASE_PILLAR)
				w.base = v;
			if (o.get(x, y, OV_WALL_SIDE, v) && v >= SIDE_PLAIN && v <= SIDE_PANEL_B)
				for (Face& F : w.faces)
					if (F.visible && F.piece <= SIDE_PILLAR)
						F.piece = (int8_t)v;
		}

		// Version 20203 is 20202 with the decoration section at the end: true for it, and the version becomes 20202 for
		// the 20202 reader
		inline bool takeDecorSection(unsigned long& version)
		{
			const bool section = version == 20203;
			version -= (unsigned long)section;
			return section;
		}

		// The decoration section: a count, then x, y, kind, value per override, each a 16-bit int (FileIO put(int) /
		// getInt). Out is anything with put(int), In anything with getInt().
		template <class Out>
		void writeOverrides(Out& out, const Overrides& o)
		{
			out.put((int)o.cells.size());
			for (const auto& e : o.cells)
			{
				out.put(std::get<0>(e.first));
				out.put(std::get<1>(e.first));
				out.put(std::get<2>(e.first));
				out.put(e.second);
			}
		}

		// Overrides outside a w x h map or of an unknown kind are dropped; an impossible count reads as no overrides (false). Without the
		// section (a 20202 map) it reads nothing.
		template <class In>
		bool readOverrides(In& in, int w, int h, Overrides& o, bool present = true)
		{
			o.cells.clear();
			if (!present)
				return true;
			const int n = in.getInt();
			if (n < 0 || n > w * h * OV_KIND_COUNT)
				return false;
			for (int i = 0; i < n; ++i)
			{
				const int x = in.getInt(), y = in.getInt(), kind = in.getInt(), value = in.getInt();
				if (x >= 0 && y >= 0 && x < w && y < h && kind >= 0 && kind < OV_KIND_COUNT)
					o.set(x, y, kind, value);
			}
			return true;
		}
	}
}

#endif
