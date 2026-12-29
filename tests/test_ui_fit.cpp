// ROBO-319: the label fit rule (game/src/UiFit.h): a label that fits stays; a longer one shrinks, never below 80 %;
// beyond that it is cut with "..." and still fits; a cut label's full text is the tooltip unless the control has one.
#include "UiFit.h"

#include <cstdio>
#include <string>

static int g_fail = 0;

static void expect(bool ok, const char* what)
{
	if (!ok)
	{
		std::printf("FAIL: %s\n", what);
		g_fail = 1;
	}
}

int main()
{
	// a monospace font: each byte is half the size wide
	const auto width = [](const std::string& t, float size)
	{ return t.size() * size * .5f; };

	const ui::fit::Result fits = ui::fit::fit("Quit", 100, 20, width); // 40 wide
	expect(fits.text == "Quit" && fits.size == 20 && !fits.cut, "a label that fits is drawn as is");

	const ui::fit::Result shrunk = ui::fit::fit("Options", 63, 20, width); // 70 wide: 90 % fits
	expect(shrunk.text == "Options" && !shrunk.cut && shrunk.size < 20 && shrunk.size >= 16 && width(shrunk.text, shrunk.size) <= 63,
		   "a slightly long label shrinks and fits");

	bool kept = true; // ROBO-428: at any width, a label that fits at 80 % or more is not cut
	for (int i = 1; i < 10000; ++i)
	{
		const float full = 100 + i * .0025f; // up to 125, 80 % of which is the box
		const auto proportional = [full](const std::string& t, float size)
		{ return full * (float)t.size() / 7 * size / 20; };
		kept = kept && !ui::fit::fit("Options", 100, 20, proportional).cut;
	}
	expect(kept, "a label that fits at 80 % or more is never cut");

	const ui::fit::Result cut = ui::fit::fit("Advanced settings", 80, 20, width); // 170 wide
	expect(cut.cut && cut.size == 16 && width(cut.text, cut.size) <= 80, "a long label stops at 80 % and fits when cut");
	expect(cut.text.size() > 3 && cut.text.compare(cut.text.size() - 3, 3, "...") == 0 &&
			   std::string("Advanced settings").rfind(cut.text.substr(0, cut.text.size() - 3), 0) == 0,
		   "the cut keeps the start of the label and ends with ...");

	expect(ui::fit::fit("x", 0, 20, width).text == "x", "a label without a box is drawn as is");
	expect(ui::fit::tooltip("", "Advanced settings") == "Advanced settings", "a cut label's text is the tooltip");
	expect(ui::fit::tooltip("Own hint", "Advanced settings") == "Own hint", "the control's own tooltip wins");
	expect(ui::fit::tooltip("", "").empty(), "no cut label, no tooltip");

	if (!g_fail)
		std::printf("ok: ui_fit\n");
	return g_fail;
}
