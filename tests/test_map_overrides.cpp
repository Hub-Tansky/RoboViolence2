// ROBO-298: decoration overrides (game/src/MapOverrides.h): the decoration section round-trips, overrides replace the
// automatic picks, the editor's cycle ends back at auto
#include "MapOverrides.h"
#include "MapProps.h"

#include <cstdio>
#include <initializer_list>
#include <vector>

using namespace bv2;
using namespace bv2::decor;

static int g_fail = 0;

static void check(bool ok, const char* what)
{
	if (!ok)
	{
		std::printf("FAIL: %s\n", what);
		g_fail = 1;
	}
}

// 16-bit ints, as FileIO put(int) and getInt() store them
struct Buffer
{
	std::vector<short> data;
	size_t at = 0;
	void put(int v) { data.push_back((short)v); }
	int getInt() { return at < data.size() ? data[at++] : 0; }
};

int main()
{
	// a 6 x 5 map: walls around, a height-2 run of three in the middle
	Grid g;
	g.w = 6, g.h = 5;
	g.heights.assign((size_t)g.w * g.h, 0);
	for (int y = 0; y < g.h; ++y)
		for (int x = 0; x < g.w; ++x)
			if (x == 0 || y == 0 || x == g.w - 1 || y == g.h - 1)
				g.heights[(size_t)y * g.w + x] = 3;
	for (int x = 2; x <= 4; ++x)
		g.heights[(size_t)2 * g.w + x] = 2;

	Overrides o;
	o.set(1, 1, OV_FLOOR_PLATE, 4);
	o.set(2, 1, OV_FLOOR_DECAL, OV_NONE);
	o.set(3, 2, OV_WALL_TOP, BASE_PILLAR);
	o.set(3, 2, OV_WALL_SIDE, SIDE_PANEL_B);
	o.set(0, 2, OV_PROP, 7);
	o.set(5, 4, OV_SPRAY, 2);

	// round trip, and entries a reader can't place are dropped
	Buffer b;
	writeOverrides(b, o);
	Overrides r;
	check(readOverrides(b, g.w, g.h, r), "the section reads back");
	check(r.cells == o.cells, "save and load keep every override");
	Buffer bad;
	bad.put(3);
	for (int v : std::initializer_list<int>{9, 1, OV_FLOOR_PLATE, 0, 1, 1, OV_KIND_COUNT, 0, 1, 1, OV_WALL_TOP, BASE_FILL_B})
		bad.put(v);
	check(readOverrides(bad, g.w, g.h, r) && r.cells.size() == 1, "out-of-map and unknown-kind overrides are dropped");
	Buffer huge;
	huge.put(g.w * g.h * OV_KIND_COUNT + 1);
	check(!readOverrides(huge, g.w, g.h, r) && r.cells.empty(), "an impossible count is rejected and reads as no overrides");
	Buffer empty;
	writeOverrides(empty, Overrides());
	check(readOverrides(empty, g.w, g.h, r) && r.cells.empty(), "an empty section is no overrides");

	// floor: the plate and the decals follow the override; no override keeps the automatic pick
	FloorPick f = pickFloor(g, 1, 1, 6);
	applyFloor(f, o, 1, 1, 6);
	check(f.plate == 4, "a plate override picks the plate");
	FloorPick f2 = pickFloor(g, 2, 1, 6);
	applyFloor(f2, o, 2, 1, 6);
	for (const Decal& d : f2.decals)
		check(d.cell < 0, "a none decal override leaves the floor clean");
	FloorPick f3 = pickFloor(g, 2, 3, 6);
	const FloorPick autoPick = f3;
	applyFloor(f3, o, 2, 3, 6);
	check(f3 == autoPick, "a cell without overrides keeps the automatic pick");
	FloorPick f4 = pickFloor(g, 1, 1, 2);
	applyFloor(f4, o, 1, 1, 2);
	check(f4.plate < 2, "a plate the look lacks falls back to the automatic pick");

	// wall: the top base and the run faces follow; corners and ends stay
	WallPick w = pickWall(g, 3, 2);
	applyWall(w, o, 3, 2);
	check(w.base == BASE_PILLAR, "a wall top override picks the top");
	check(w.faces[0].visible && w.faces[0].piece == SIDE_PANEL_B && w.faces[2].piece == SIDE_PANEL_B,
		  "a side override sets the run faces");
	WallPick end = pickWall(g, 2, 2);
	const int endPiece = end.faces[0].piece;
	Overrides side;
	side.set(2, 2, OV_WALL_SIDE, SIDE_PLAIN);
	applyWall(end, side, 2, 2);
	check(endPiece == SIDE_CORNER && end.faces[0].piece == SIDE_CORNER, "corners keep their piece");

	// props: the override's prop on its wall top, nothing else there
	const std::vector<props::Prop> ps = props::placeProps(g, 0, o);
	int at = 0;
	for (const props::Prop& P : ps)
		if (P.x == 0 && P.y == 2)
			++at, check(P.cell == 7 && P.z == 3, "a prop override puts its prop on the wall top");
	check(at == 1, "one prop on an overridden wall top");
	Overrides none;
	none.set(0, 2, OV_PROP, OV_NONE);
	for (const props::Prop& P : props::placeProps(g, 0, none))
		check(!(P.x == 0 && P.y == 2), "a none prop override clears the wall top");

	unsigned long version = 20203;
	check(takeDecorSection(version) && version == 20202, "20203 reads as 20202 with the section");
	check(!takeDecorSection(version) && version == 20202, "20202 has no section");

	int v;
	// inserting or removing a row or column moves the overrides with their cells
	Overrides m;
	m.set(2, 1, OV_WALL_TOP, BASE_FILL_B);
	m.set(2, 3, OV_FLOOR_PLATE, 1);
	m.set(4, 3, OV_PROP, 5);
	shiftOverrides(m, 1, 2, 1); // a row inserted at y 2
	check(m.get(2, 1, OV_WALL_TOP, v) && m.get(2, 4, OV_FLOOR_PLATE, v) && m.get(4, 4, OV_PROP, v) && m.cells.size() == 3,
		  "an inserted row moves the overrides at and above it");
	shiftOverrides(m, 0, 4, -1); // column x 4 removed
	check(!m.get(4, 4, OV_PROP, v) && m.get(2, 4, OV_FLOOR_PLATE, v) && m.cells.size() == 2,
		  "a removed column takes its overrides with it");

	// the editor's cycle: auto, each choice, then auto again
	Overrides c;
	const size_t n = overrideChoices(OV_WALL_TOP, 6).size();
	for (size_t i = 0; i < n; ++i)
	{
		cycleOverride(c, 1, 1, OV_WALL_TOP, 6);
		check(c.get(1, 1, OV_WALL_TOP, v) && v == overrideChoices(OV_WALL_TOP, 6)[i], "the cycle steps through the choices");
	}
	cycleOverride(c, 1, 1, OV_WALL_TOP, 6);
	check(!c.get(1, 1, OV_WALL_TOP, v), "past the last choice the cell is automatic again");

	if (!g_fail)
		std::printf("map overrides OK\n");
	return g_fail;
}
