// ROBO-258, ROBO-465: skin names, bot shells and the team recolour (game/src/Skins.h)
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

	// The 17 approved faces (owner 2026-11-24); face 08 is the default skin's name
	check(FACE_COUNT == 17, "17 faces");
	const char* approved[] = {"01", "02", "03", "05", "06", "07", "08", "09", "14", "15", "16", "18", "20", "21", "22", "23", "25"};
	for (int i = 0; i < FACE_COUNT; ++i)
	{
		const std::string want = std::string(approved[i]) == "08" ? std::string(DEFAULT_SKIN) : std::string("face") + approved[i];
		check(want == FACES[i], ("face order: " + want).c_str());
		check(std::string(FACES[i]).size() <= SKIN_NAME_MAX, "every face name fits a packet");
	}

	// ROBO-465: 29 shells, each with its own packet-sized name that the start of the game keeps
	check(SHELL_COUNT == 29, "29 shells");
	for (int i = 0; i < SHELL_COUNT; ++i)
	{
		const std::string name = SHELLS[i].skin;
		check(name.size() <= SKIN_NAME_MAX && !isFace(name), ("a shell name fits a packet and is no face: " + name).c_str());
		check(findShell(name) == &SHELLS[i], ("a shell name is there once: " + name).c_str());
		check(keptName(name) == name, "a saved shell stays");
	}
	check(shellId(SHELLS[0], FREE) == "models/shells/auger-free" && shellId(SHELLS[0], BLUE) == "models/shells/auger-blue" &&
			  shellId(SHELLS[0], RED) == "models/shells/auger-red",
		  "a model for each team");
	check(keptName("face05") == "face05" && keptName("skin10") == "skin10" && keptName("skin05") == DEFAULT_SKIN, "saved faces stay");
	for (const char* name : {"", "ball99", "Ball07", "ball07x", "../x", "skin10"})
		check(findShell(name) == nullptr, "no shell for another name");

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

	// ROBO-279, ROBO-285: a name that is no face (a BV2 skin, unknown, empty, too long, a path) is the default face
	for (const char* name : {"skin05", "skin23", "abc", "", "skin100", "../x", "a/b", "Face05"})
		check(drawnName(name) == DEFAULT_SKIN, (std::string("default face for ") + name).c_str());
	check(drawnName("face05") == "face05" && drawnName("skin10") == "skin10", "a face stays");

	// Team mask recolour, as design/tools/export_assets.py recolour() made the blue previews
	{
		std::vector<unsigned char> rgb = {232, 52, 58, 116, 26, 29, 10, 200, 30};
		const std::vector<unsigned char> mask = {255, 255, 255, 255, 255, 255, 0, 0, 0};
		check(paintMask(rgb, 3, mask, 3, 3, 1, TEAM_BLUE), "sizes match");
		check(rgb[0] == 47 && rgb[1] == 123 && rgb[2] == 255, "paint red becomes team blue");
		check(rgb[3] == 23 && rgb[4] == 61 && rgb[5] == 127, "a darker red becomes a darker blue");
		check(rgb[6] == 10 && rgb[7] == 200 && rgb[8] == 30, "unmasked pixels keep their colour");
		std::vector<unsigned char> again = {232, 52, 58};
		paintMask(again, 3, {255}, 1, 1, 1, TEAM_RED);
		check(again[0] >= 230 && again[1] >= 50 && again[1] <= 52 && again[2] >= 56 && again[2] <= 58, "team red keeps the paint");
		std::vector<unsigned char> bright = {255, 255, 255, 9};
		paintMask(bright, 4, {255}, 1, 1, 1, TEAM_BLUE);
		check(bright[2] == 255 && bright[3] == 9, "clamped, alpha untouched");
		std::vector<unsigned char> wrong = {1, 2, 3};
		check(!paintMask(wrong, 3, {255, 255}, 1, 1, 1, TEAM_BLUE) && wrong[0] == 1, "size mismatch changes nothing");
	}

	if (!g_fail)
		std::printf("ok: skins\n");
	return g_fail;
}
