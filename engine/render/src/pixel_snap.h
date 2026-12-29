#ifndef ROBO_RENDER_PIXEL_SNAP_H
#define ROBO_RENDER_PIXEL_SNAP_H

#include "gpu.h"
#include <SDL3/SDL_rect.h>
#include <cmath>

namespace robo::render
{
	// MSAA would smear a menu's one pixel lines and box edges over two pixels. Moving an upright rectangle's edges to the
	// pixel edges covers the same pixels as no MSAA, and moving uv along keeps the image in place.
	// p: projection, column by column
	inline void snapToPixels(Vertex (&quad)[4], const float* p, const SDL_Rect& viewport)
	{
		if (p[3] != 0 || p[7] != 0 || p[11] != 0) // perspective: the game world
			return;
		const auto same = [&quad](int a, int b, int axis)
		{ return std::fabs(quad[a].position[axis] - quad[b].position[axis]) < 0.0001f; };
		const int across = same(0, 1, 0) ? 0 : 1; // the axis that the edge from corner 0 to corner 3 runs along
		if (!same(0, 1, across) || !same(2, 3, across) || !same(0, 3, 1 - across) || !same(1, 2, 1 - across))
			return;
		const Vertex old[4] = {quad[0], quad[1], quad[2], quad[3]};
		const float size[2] = {static_cast<float>(viewport.w), static_cast<float>(viewport.h)};
		for (int axis = 0; axis < 2; ++axis)
		{
			const Vertex& end = old[axis == across ? 3 : 1];
			const float length = end.position[axis] - old[0].position[axis];
			const float scale = p[axis * 5] * size[axis] / 2 * (axis ? -1.f : 1.f); // pixels per eye unit, y down
			const float origin = (axis ? 1 - p[13] : 1 + p[12]) * size[axis] / 2;
			if (length == 0 || scale == 0)
				continue;
			for (int i = 0; i < 4; ++i)
			{
				// A pixel is covered when its middle is
				const float to = (std::ceil(old[i].position[axis] * scale + origin - 0.5f) - origin) / scale;
				const float part = (to - old[i].position[axis]) / length;
				quad[i].position[axis] = to;
				for (int k = 0; k < 2; ++k)
					quad[i].uv[k] += part * (end.uv[k] - old[0].uv[k]);
			}
		}
	}
} // namespace robo::render

#endif
