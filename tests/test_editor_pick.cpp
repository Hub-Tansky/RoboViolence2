// ROBO-337: the tile the editor's decoration tool picks (game/src/EditorPick.h): the wall under the mouse, the border walls
// and the map corners included
#include "EditorPick.h"

#include <array>
#include <cstdio>

typedef std::array<float, 3> Point;

static int g_fail = 0;

// The camera sits 14 above (cx, cy); the mouse points at (x, y, z)
static void check(const bv2::decor::Grid& g, float cx, float cy, const Point& at, int wantX, int wantY, const char* what)
{
	const Point eye = {cx, cy, 14};
	const float t = 20 / (14 - at[2]); // well below the floor
	const Point end = {eye[0] + (at[0] - eye[0]) * t, eye[1] + (at[1] - eye[1]) * t, eye[2] + (at[2] - eye[2]) * t};
	int x = -1, y = -1;
	bv2::editor::pickDecorCell(g, eye, end, x, y);
	if (x != wantX || y != wantY)
	{
		std::printf("FAIL: %s: tile %d, %d, want %d, %d\n", what, x, y, wantX, wantY);
		g_fail = 1;
	}
}

int main()
{
	// a 20 x 16 map: border walls 3 high, a wall 5 high at (12, 8), one 1 high at (5, 8)
	bv2::decor::Grid g;
	g.w = 20, g.h = 16;
	g.heights.assign((size_t)g.w * g.h, 0);
	for (int y = 0; y < g.h; ++y)
		for (int x = 0; x < g.w; ++x)
			if (x == 0 || y == 0 || x == g.w - 1 || y == g.h - 1)
				g.heights[(size_t)y * g.w + x] = 3;
	g.heights[(size_t)8 * g.w + 12] = 5;
	g.heights[(size_t)8 * g.w + 5] = 1;

	const float cx = 10, cy = 8;
	// every border wall top, corners included
	for (int y = 0; y < g.h; ++y)
		for (int x = 0; x < g.w; ++x)
			if (g.at(x, y) == 3)
				check(g, cx, cy, {x + 0.5f, y + 0.5f, 3}, x, y, "a border wall top");
	check(g, cx, cy, {12.5f, 8.5f, 5}, 12, 8, "the top of a tall wall");
	check(g, cx, cy, {12.0f, 8.4f, 2.5f}, 12, 8, "the side of a tall wall");
	check(g, 16, 5, {13, 8.9f, 4.5f}, 12, 8, "the side of a tall wall near its edge, between two whole heights"); // ROBO-424
	check(g, cx, cy, {5.5f, 8.5f, 1}, 5, 8, "the top of a low wall");
	check(g, cx, cy, {8.5f, 4.5f, 0}, 8, 4, "the open floor");
	check(g, cx, cy, {-6, -6, 0}, 0, 0, "past the bottom left corner");
	check(g, cx, cy, {40, 40, 0}, 19, 15, "past the top right corner");

	if (!g_fail)
		std::printf("editor pick OK\n");
	return g_fail;
}
