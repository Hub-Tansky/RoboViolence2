// Ball skins (ADR ROBO-258, ADR ROBO-285): full-colour skins from the art pack with a team mask. The shells
// (ADR ROBO-465), bot skins and the team recolour. No OpenGL here, so tests/test_skins.cpp runs it headless.
#ifndef BV2_SKINS_H
#define BV2_SKINS_H

#include <string>
#include <vector>

namespace bv2
{
	namespace skins
	{
		// Network packets carry a skin name in 7 bytes, so a name has at most 6 characters
		const size_t SKIN_NAME_MAX = 6;
		// The default skin (cl_skin): face 08, Ivory Serenity (owner 2026-11-24)
		const char* const DEFAULT_SKIN = "skin10";

		// The 17 painted faces (owner 2026-11-24), for saved names and peers; no longer in the picker (ROBO-465). Face 08 keeps the name of the default skin, so
		// old configs and older clients that show skin10 stay on it.
		const char* const FACES[] = {"face01", "face02", "face03", "face05", "face06", "face07", "skin10", "face09",
									 "face14", "face15", "face16", "face18", "face20", "face21", "face22", "face23", "face25"};
		const int FACE_COUNT = (int)(sizeof(FACES) / sizeof(FACES[0]));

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

		// The shell a skin name stands for, or nullptr for a face or an unknown name
		inline const Shell* findShell(const std::string& name)
		{
			for (const Shell& shell : SHELLS)
				if (name == shell.skin)
					return &shell;
			return nullptr;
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

		// Full-colour skin files are art pack ids: "skins/<name>" (RGB, 512x256 equirectangular) and "skins/<name>_mask"
		// (white where team colour goes)
		inline std::string colourId(const std::string& name)
		{
			return "skins/" + name;
		}
		inline std::string maskId(const std::string& name)
		{
			return "skins/" + name + "_mask";
		}

		// True when name is one of the art pack's faces
		inline bool isFace(const std::string& name)
		{
			for (int i = 0; i < FACE_COUNT; ++i)
				if (name == FACES[i])
					return true;
			return false;
		}

		// The skin painted on the plain ball for name: a name that is no face (a shell, a BV2 skin of v0.0.6 and older, an
		// unknown or invalid name) is the default face, so a peer can't make the game open a file outside main/skins/
		inline std::string drawnName(const std::string& name)
		{
			return isFace(name) ? name : DEFAULT_SKIN;
		}

		// The cl_skin kept at start: shells and faces stay, any other name becomes the default skin
		inline std::string keptName(const std::string& name)
		{
			return findShell(name) ? name : drawnName(name);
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

		// Team red the skins are painted in (design/tools/export_assets.py RED); its brightness is the recolour's 1.0
		const float PAINT_RED[3] = {232.0f, 52.0f, 58.0f};
		// Team colours on the mask, 0..1 (the export preview's blue; the red the art is painted in)
		const float TEAM_RED[3] = {232.0f / 255.0f, 52.0f / 255.0f, 58.0f / 255.0f};
		const float TEAM_BLUE[3] = {47.0f / 255.0f, 123.0f / 255.0f, 255.0f / 255.0f};

		// Rounds a 0..255 channel down. It went through 0..1 floats: the epsilon keeps 47/255*255 at 47, as the export's
		// 0..255 maths
		inline unsigned char toByte(double v)
		{
			v += 1e-3;
			return (unsigned char)(v < 0.0 ? 0.0 : (v > 255.0 ? 255.0 : v));
		}

		// Recolours a full-colour skin where its mask is set, as the export tool made the blue previews: each masked
		// pixel keeps its brightness relative to the paint red and takes colour (0..1). rgb is width*height*bpp bytes
		// (bpp 3 or 4); mask is width*height*maskBpp bytes, set where its first channel is above half. False, and
		// rgb unchanged, when the sizes don't match.
		inline bool paintMask(std::vector<unsigned char>& rgb, int bpp, const std::vector<unsigned char>& mask, int maskBpp,
							  int width, int height, const float colour[3])
		{
			const size_t pixels = (size_t)width * (size_t)height;
			if (width <= 0 || height <= 0 || bpp < 3 || maskBpp < 1 || rgb.size() != pixels * (size_t)bpp ||
				mask.size() != pixels * (size_t)maskBpp)
				return false;
			const double paint = PAINT_RED[0] * 0.3 + PAINT_RED[1] * 0.59 + PAINT_RED[2] * 0.11;
			for (size_t p = 0; p < pixels; ++p)
			{
				if (mask[p * (size_t)maskBpp] <= 127)
					continue;
				unsigned char* px = &rgb[p * (size_t)bpp];
				const double lum = (px[0] * 0.3 + px[1] * 0.59 + px[2] * 0.11) / paint;
				for (int c = 0; c < 3; ++c)
				{
					px[c] = toByte(lum * colour[c] * 255.0);
				}
			}
			return true;
		}
	}
}

#endif
