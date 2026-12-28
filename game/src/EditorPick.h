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
		// The first cell on the ray from `from` (above the walls) through `to` (below the floor) whose wall the ray meets,
		// walked cell by cell; else the floor cell the ray ends on, moved onto the map when it lies outside. V is any point
		// with operator[] for x, y, z (CVector3f).
		template <class V>
		void pickDecorCell(const decor::Grid& g, const V& from, const V& to, int& x, int& y)
		{
			const float dx = to[0] - from[0], dy = to[1] - from[1], drop = from[2] - to[2];
			const float floorT = from[2] / drop; // where the ray meets the floor
			x = (int)std::floor(from[0]);
			y = (int)std::floor(from[1]);
			for (;;)
			{
				// where the ray leaves this cell; it falls, so that is its lowest point over the cell
				const float tx = dx == 0 ? floorT : ((float)(dx > 0 ? x + 1 : x) - from[0]) / dx;
				const float ty = dy == 0 ? floorT : ((float)(dy > 0 ? y + 1 : y) - from[1]) / dy;
				const float t = std::min(tx, ty);
				const int h = g.at(x, y);
				if (h > 0 && h != decor::BORDER && from[2] - drop * std::min(t, floorT) <= (float)h)
					return;
				if (t >= floorT)
					break;
				if (tx <= ty)
					x += dx > 0 ? 1 : -1;
				else
					y += dy > 0 ? 1 : -1;
			}
			x = std::max(0, std::min(x, g.w - 1));
			y = std::max(0, std::min(y, g.h - 1));
		}
	}
}

#endif
