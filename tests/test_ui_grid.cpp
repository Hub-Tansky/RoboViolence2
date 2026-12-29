// ROBO-305: the interface grid is 600 high and as wide as the viewport's aspect; 800 wide layouts anchor left, centre
// or right, and window pixels map back to the same grid units.
#include "UiGrid.h"

#include <cmath>
#include <cstdio>

static bool near(float a, float b)
{
	return std::fabs(a - b) < 0.5f;
}

int main()
{
	int failures = 0;
	auto check = [&](bool ok, const char* what)
	{ if (!ok) std::printf("FAIL %s\n", what), ++failures; };

	check(near(ui::gridWidth(800, 600), 800), "4:3 is 800 wide");
	check(near(ui::gridWidth(1920, 1080), 1066.7f), "16:9 is 1067 wide");
	check(near(ui::gridWidth(1280, 720), 1066.7f), "720p is the same grid as 1080p");
	check(near(ui::gridWidth(1920, 1200), 960), "16:10 is 960 wide");
	check(near(ui::gridWidth(3440, 1440), 1433.3f), "21:9 is 1433 wide");
	check(near(ui::gridWidth(1280, 1024), 800), "narrower than 4:3 keeps 800");
	check(near(ui::gridWidth(0, 0), 800), "empty window keeps 800");

	const float w = ui::gridWidth(1920, 1080);
	check(near(ui::anchorShift(ui::ANCHOR_LEFT, w), 0), "left anchor");
	check(near(ui::anchorShift(ui::ANCHOR_CENTRE, w), 133.3f), "centre anchor");
	check(near(ui::anchorShift(ui::ANCHOR_RIGHT, w), 266.7f), "right anchor");

	const view::Rect full{1920, 1080};
	check(near(ui::toGridX(1920, full), w) && near(ui::toGridY(1080, full), 600), "window corner is the grid corner");
	check(near(ui::toGridX(960, full), w / 2), "window centre is the grid centre");
	// a unit is square: 100 pixels across and down are the same number of units
	check(near(ui::toGridX(100, full), ui::toGridY(100, full)), "units are square");

	// the scissor lands where the ortho draws, also when a window narrower than 4:3 keeps the 800 grid
	const view::Rect tall{1280, 1024};
	const ui::PixelRect r = ui::toPixels(400, 0, 100, 600, tall);
	check(near(r.x, 640) && near(r.w, 160) && near(r.y, 0) && near(r.h, 1024), "5:4 scissor follows the 800 grid");
	const ui::PixelRect c = ui::toPixels(0, 0, w, 600, full);
	check(near(c.x, 0) && near(c.w, 1920) && near(c.h, 1080), "16:9 scissor spans the window");

	// ROBO-457: a border drawn at the right or top end keeps its last pixel
	const ui::PixelBox box = ui::touchedPixels({100.9f, 20.9f, 50.9f, 30.9f});
	check(box.x == 100 && box.x + box.w == 152 && box.y == 20 && box.y + box.h == 52, "the scissor holds every touched pixel");

	if (failures == 0)
		std::printf("ok\n");
	return failures ? 1 : 0;
}
