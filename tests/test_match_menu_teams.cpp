// ROBO-505: the match menu shows only the team rows the server allows (game/src/MatchMenuTeams.h, Client::update).
#include "MatchMenuTeams.h"

#include <cstdio>

int main()
{
	int failures = 0;
	auto check = [&](const matchMenu::Teams& t, bool autoAssign, bool blue, bool red, const char* what)
	{ if (t.autoAssign != autoAssign || t.blue != blue || t.red != red || !t.spectate) std::printf("FAIL %s\n", what), ++failures; };

	check(matchMenu::teams(true, false), true, true, true, "no auto-balance: all four rows");
	check(matchMenu::teams(true, true), true, false, false, "auto-balance: no blue or red row");
	check(matchMenu::teams(false, false), false, false, false, "match full: only Spectate");
	check(matchMenu::teams(false, true), false, false, false, "match full with auto-balance: only Spectate");

	if (!failures)
		std::printf("ok: match_menu_teams\n");
	return failures ? 1 : 0;
}
