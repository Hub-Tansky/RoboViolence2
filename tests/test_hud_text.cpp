// ROBO-310: HUD text rules (game/src/HudText.h): outlines carry no colour codes, chat lines lose their team mark.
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

	// ROBO-327: the console (~) shows the same lines; its events tab drops every mark, its chat tab only the leading one
	check(ui::withoutTeamMarks("{Zeven \x03[bot]\x08 -----Shotgun-----> }ck Deadpool \x03[bot]", true) ==
			  "Zeven \x03[bot]\x08 -----Shotgun-----> ck Deadpool \x03[bot]",
		  "console events tab: kill line loses both marks");

	if (failures == 0)
		std::printf("hud_text: all passed\n");
	return failures ? 1 : 0;
}
