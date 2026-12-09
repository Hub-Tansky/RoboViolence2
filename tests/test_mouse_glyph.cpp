// ROBO-314: key chips draw Mouse1, Mouse2 and Mouse3 as mouse pictograms (game/src/MouseGlyph.h).
#include "MouseGlyph.h"

#include <cstdio>
#include <cstring>

int main()
{
	int failures = 0;
	auto check = [&](bool ok, const char* what)
	{ if (!ok) std::printf("FAIL %s\n", what), ++failures; };
	auto is = [](const char* got, const char* want)
	{ return got && std::strcmp(got, want) == 0; };

	check(is(ui::mouseGlyph("Mouse1"), "mouse-left"), "Mouse1 is the left click");
	check(is(ui::mouseGlyph("Mouse2"), "mouse-right"), "Mouse2 is the right click");
	check(is(ui::mouseGlyph("Mouse3"), "mouse-middle"), "Mouse3 is the middle click");
	check(!ui::mouseGlyph("Mouse4"), "Mouse4 stays text");
	check(!ui::mouseGlyph("Mouse"), "a bare Mouse stays text");
	check(!ui::mouseGlyph("Mouse10"), "Mouse10 stays text");
	check(!ui::mouseGlyph("W"), "a keyboard key stays text");
	check(!ui::mouseGlyph(""), "an empty chip stays text");
	check(!ui::mouseGlyph(nullptr), "no label stays text");

	if (failures == 0)
		std::printf("mouse_glyph: all passed\n");
	return failures ? 1 : 0;
}
