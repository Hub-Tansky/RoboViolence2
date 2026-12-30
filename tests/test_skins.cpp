// ROBO-465: skin names, team models and bot shells (game/src/Skins.h)
#include "Skins.h"

#include <cstdio>
#include <string>
#include <vector>

static int g_fail = 0;

static void check(bool ok, const char* what)
{
	if (!ok)
	{
		std::printf("FAIL: %s\n", what);
		g_fail = 1;
	}
}

int main()
{
	using namespace bv2::skins;

	// ROBO-465: 28 shells, each with its own packet-sized name that the start of the game keeps
	check(SHELL_COUNT == 28, "28 shells");
	for (int i = 0; i < SHELL_COUNT; ++i)
	{
		const std::string name = SHELLS[i].skin;
		check(name.size() <= SKIN_NAME_MAX, ("a shell name fits a packet: " + name).c_str());
		check(&shellFor(name.c_str()) == &SHELLS[i], ("a shell name is there once: " + name).c_str());
	}
	check(shellId(SHELLS[0], FREE) == "models/shells/current-free" && shellId(SHELLS[0], BLUE) == "models/shells/current-blue" &&
			  shellId(SHELLS[0], RED) == "models/shells/current-red",
		  "a model for each team");
	// An old face or any other name is the default shell, Olivine
	check(std::string(DEFAULT_SKIN) == "ball25", "Olivine is the default");
	for (const char* name : {"", "ball99", "Ball25", "ball07x", "../x", "a/b", "face05", "skin10"})
		check(std::string(shellFor(name).model) == "basalt", (std::string("the default shell for ") + name).c_str());

	// Bot shells: random among the free ones, never one another bot wears while one is free
	std::vector<int> taken;
	for (int n = 0; n < SHELL_COUNT; ++n)
	{
		const int shell = pickShell(taken, n * 7919 + 13);
		bool repeat = false;
		for (int t : taken)
			repeat = repeat || t == shell;
		check(shell >= 0 && shell < SHELL_COUNT && !repeat, "a free shell while one is left");
		taken.push_back(shell);
	}
	const int full = pickShell(taken, 5);
	check(full >= 0 && full < SHELL_COUNT, "any shell once all are worn");
	check(pickShell({}, -1) >= 0 && pickShell({}, -2147483647 - 1) >= 0, "negative rolls are safe");

	float grip[3];
	gripColour(SHELLS[0], RED, grip);
	check(grip[0] == TEAM_RED[0] && grip[2] == TEAM_RED[2], "a red team grip");
	gripColour(SHELLS[0], FREE, grip);
	check(grip[0] == 180 / 255.0f && grip[2] == 251 / 255.0f, "the shell's own grip outside team games");

	if (!g_fail)
		std::printf("ok: skins\n");
	return g_fail;
}
