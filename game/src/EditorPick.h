// ROBO-337: the tile the editor's decoration tool works on. Unlike the other tools, which look at the floor under the
// mouse and stay inside the border walls, it takes the wall top (or side) the mouse points at, border walls and map
// corners included. Plain C++: tests/test_editor_pick.cpp drives it without a window.
#ifndef BV2_EDITOR_PICK_H
#define BV2_EDITOR_PICK_H

#include "MapDecor.h"

#include <algorithm>
#include <cmath>

namespace bv2
{
	namespace editor
	{
		const int MAX_WALL_HEIGHT = 5; // the tallest wall tool

		// The first cell on the ray from `from` (above the map) through `to` (below it) whose wall reaches the ray, seen
		// one wall unit at a time; else the floor cell the ray ends on, moved onto the map when it lies outside. V is any
		// point with operator[] for x, y, z (CVector3f).
		template <class V>
		void pickDecorCell(const decor::Grid& g, const V& from, const V& to, int& x, int& y)
		{
			for (int z = MAX_WALL_HEIGHT; z >= 0; --z)
			{
				const float t = (from[2] - (float)z) / (from[2] - to[2]);
				x = (int)std::floor(from[0] + (to[0] - from[0]) * t);
				y = (int)std::floor(from[1] + (to[1] - from[1]) * t);
				const int h = g.at(x, y);
				if (z > 0 && h != decor::BORDER && h >= z)
					return;
			}
			x = std::max(0, std::min(x, g.w - 1));
			y = std::max(0, std::min(y, g.h - 1));
		}
	}
}

#endif
