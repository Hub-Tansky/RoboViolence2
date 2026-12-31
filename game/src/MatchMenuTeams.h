// The match menu's team rows (ROBO-505): only the ones the server lets this player pick show, and they close up.
// Plain C++: tests/test_match_menu_teams.cpp drives it without a window.
#pragma once

namespace matchMenu
{
	struct Teams
	{
		bool autoAssign, blue, red, spectate;
	};

	// joinOpen: a spectator may still join (sv_maxPlayerInGame). autoBalance: the server picks the team (sv_autoBalance).
	inline Teams teams(bool joinOpen, bool autoBalance)
	{
		const bool pick = joinOpen && !autoBalance;
		return {joinOpen, pick, pick, true};
	}
}
