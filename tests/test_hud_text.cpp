// ROBO-310: HUD text rules (game/src/HudText.h): outlines carry no colour codes, chat lines lose their team mark.
// ROBO-327: console lines (ui::consoleLine).
#include "HudText.h"

#include <cstdio>

int main()
{
	int failures = 0;
	auto check = [&](bool ok, const char* what)
	{ if (!ok) std::printf("FAIL %s\n", what), ++failures; };

	check(ui::colourless("Spool \x03[bot]") == "Spool [bot]", "the bot tag's colour code leaves the outline text");
	check(ui::colourless("plain") == "plain", "text without codes stays");
	check(ui::colourless("a\n\x04\x62") == "a\nb", "a line break stays");
	check(ui::withoutTeamMarks("}\x04 (Team)Robo : \x08hi", false) == "\x04 (Team)Robo : \x08hi", "chat: red mark goes");
	check(ui::withoutTeamMarks("{\x01 Robo : \x08{a} b", false) == "\x01 Robo : \x08{a} b", "chat: blue mark goes, typed braces stay");
	check(ui::withoutTeamMarks("{smile} hi", false) == "{smile} hi", "chat: a leading brace without a code stays");
	check(ui::withoutTeamMarks("}Bob\x08 -----x-----> {Ann", true) == "Bob\x08 -----x-----> Ann", "event: every mark goes");

	// ROBO-327: console (~) lines. Events tab: kill lines lose every mark, other output keeps braces.
	check(ui::consoleLine("{Zeven \x03[bot]\x08 -----Shotgun-----> }ck Deadpool \x03[bot]", true) ==
			  "Zeven \x03[bot]\x08 -----Shotgun-----> ck Deadpool \x03[bot]",
		  "console events tab: kill line loses both marks");
	check(ui::consoleLine(": set sv_gameName {RV} x", true) == ": set sv_gameName {RV} x", "console: typed command echo keeps braces");
	check(ui::consoleLine("\x03> sv_gameName {RV} x", true) == "\x03> sv_gameName {RV} x", "console: system line keeps braces");
	check(ui::consoleLine("> sv_gameName {RV} x", true) == "> sv_gameName {RV} x", "console: getvar output keeps braces");
	check(ui::consoleLine("[01] {RV}Bob", true) == "[01] {RV}Bob", "console: player list keeps braces");
	check(ui::consoleLine("}\x04 Robo : \x08{a}", false) == "\x04 Robo : \x08{a}", "console chat tab: mark goes, typed braces stay");

	if (failures == 0)
		std::printf("hud_text: all passed\n");
	return failures ? 1 : 0;
}
