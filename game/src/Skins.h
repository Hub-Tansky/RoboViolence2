// Ball skins: the modelled shells (ADR ROBO-465) and which one a server bot wears. No OpenGL here, so
// tests/test_skins.cpp runs it headless.
#ifndef BV2_SKINS_H
#define BV2_SKINS_H

#include <cstring>
#include <string>
#include <vector>

namespace bv2
{
	namespace skins
	{
		// Network packets carry a skin name in 7 bytes, so a name has at most 6 characters
		const size_t SKIN_NAME_MAX = 6;
		// The default skin (cl_skin): Basalt (owner 2026-12-30)
		const char* const DEFAULT_SKIN = "ball25";

		// The ball bodies v2 (ROBO-465): modelled shells from the art pack, in picker order. Peers send the skin name; the
		// model ids come only from this table.
		struct Shell
		{
			const char* skin; // on the wire and in cl_skin
			const char* model; // models/shells/<model>-free, -blue, -red
			const char* nameKey; // its name on the Appearance page
			unsigned char grip[3]; // the gun grip's colour outside team games
		};
		const Shell SHELLS[] = {
			{"ball07", "auger", "lang_skin_auger", {255, 119, 50}},
			{"ball25", "basalt", "lang_skin_basalt", {0, 215, 147}},
			{"ball01", "carbide", "lang_skin_carbide", {255, 25, 142}},
			{"ball30", "caterpillar", "lang_skin_caterpillar", {156, 232, 0}},
			{"ball26", "chevron", "lang_skin_chevron", {146, 45, 253}},
			{"ball18", "cobalt", "lang_skin_cobalt", {65, 96, 255}},
			{"ball17", "current", "lang_skin_current", {180, 42, 251}},
			{"ball29", "drift", "lang_skin_drift", {255, 23, 107}},
			{"ball27", "gravel", "lang_skin_gravel", {255, 98, 84}},
			{"ball45", "hex-weave", "lang_skin_hexWeave", {187, 116, 252}},
			{"ball22", "honeycomb", "lang_skin_honeycomb", {255, 149, 3}},
			{"ball31", "interlace", "lang_skin_interlace", {216, 245, 255}},
			{"ball40", "k-drop", "lang_skin_kDrop", {23, 132, 255}},
			{"ball11", "le-mans", "lang_skin_leMans", {255, 36, 123}},
			{"ball16", "magma", "lang_skin_magma", {255, 76, 10}},
			{"ball44", "mixer", "lang_skin_mixer", {250, 36, 178}},
			{"ball39", "orbit", "lang_skin_orbit", {166, 187, 253}},
			{"ball35", "pixel-m", "lang_skin_pixelM", {255, 70, 35}},
			{"ball36", "prism", "lang_skin_prism", {17, 188, 202}},
			{"ball03", "rampart", "lang_skin_rampart", {255, 159, 8}},
			{"ball33", "spark", "lang_skin_spark", {70, 126, 255}},
			{"ball37", "sunburst", "lang_skin_sunburst", {235, 97, 54}},
			{"ball13", "switchback", "lang_skin_switchback", {12, 243, 136}},
			{"ball02", "tessera", "lang_skin_tessera", {0, 220, 189}},
			{"ball05", "titan", "lang_skin_titan", {168, 77, 255}},
			{"ball28", "traction", "lang_skin_traction", {4, 239, 238}},
			{"ball21", "truss", "lang_skin_truss", {255, 225, 27}},
			{"ball09", "turbine", "lang_skin_turbine", {0, 207, 250}},
			{"ball06", "vortex", "lang_skin_vortex", {134, 247, 28}},
		};
		const int SHELL_COUNT = (int)(sizeof(SHELLS) / sizeof(SHELLS[0]));

		// The shell a skin name stands for. Any other name (an old face, which older clients still send, or anything invalid)
		// is the default shell, so a peer can't make the game open another file
		inline const Shell& shellFor(const char* name)
		{
			const Shell* found = &SHELLS[0];
			for (const Shell& shell : SHELLS)
			{
				if (std::strcmp(name, shell.skin) == 0)
					return shell;
				if (std::strcmp(DEFAULT_SKIN, shell.skin) == 0)
					found = &shell;
			}
			return *found;
		}

		// A shell's model outside team games (FREE) or on a team
		enum Finish
		{
			FREE,
			BLUE,
			RED
		};
		inline std::string shellId(const Shell& shell, Finish finish)
		{
			return std::string("models/shells/") + shell.model + (finish == BLUE ? "-blue" : finish == RED ? "-red"
																										   : "-free");
		}

		// Shell of a new server bot: a random one (roll, e.g. rand()) among those no other bot wears (taken holds their
		// SHELLS indexes), or among all once every shell is worn
		inline int pickShell(const std::vector<int>& taken, int roll)
		{
			std::vector<int> free;
			for (int i = 0; i < SHELL_COUNT; ++i)
			{
				bool used = false;
				for (int t : taken)
					used = used || t == i;
				if (!used)
					free.push_back(i);
			}
			if (roll < 0)
				roll = -(roll + 1);
			return free.empty() ? roll % SHELL_COUNT : free[(size_t)roll % free.size()];
		}

		// Team colours of the gun grip, 0..1
		const float TEAM_RED[3] = {232.0f / 255.0f, 52.0f / 255.0f, 58.0f / 255.0f};
		const float TEAM_BLUE[3] = {47.0f / 255.0f, 123.0f / 255.0f, 255.0f / 255.0f};

		// The gun grip's colour, 0..1: the team's, or the shell's own outside team games
		inline void gripColour(const Shell& shell, Finish finish, float out[3])
		{
			for (int i = 0; i < 3; ++i)
				out[i] = finish == RED ? TEAM_RED[i] : finish == BLUE ? TEAM_BLUE[i]
																	  : (float)shell.grip[i] / 255.0f;
		}
	}
}

#endif
