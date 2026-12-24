// Ball skins (ADR ROBO-258, ADR ROBO-285): full-colour skins from the art pack with a team mask. Names, picker order,
// bot faces and the team recolour. No OpenGL here, so tests/test_skins.cpp runs it headless.
#ifndef BV2_SKINS_H
#define BV2_SKINS_H

#include <cmath>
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

		// The 17 approved faces (owner 2026-11-24), in picker order. Face 08 keeps the name of the default skin, so
		// old configs and older clients that show skin10 stay on it.
		const char* const FACES[] = {"face01", "face02", "face03", "face05", "face06", "face07", "skin10", "face09",
									 "face14", "face15", "face16", "face18", "face20", "face21", "face22", "face23", "face25"};
		const int FACE_COUNT = (int)(sizeof(FACES) / sizeof(FACES[0]));
		// Their names on the Appearance page (GUI round 7), in the same order
		const char* const FACE_NAMES[] = {"lang_skin_fracturedPorcelain", "lang_skin_redlineBrow", "lang_skin_salvagedJaw", "lang_skin_amberObsidian",
										  "lang_skin_tungstenGoggles", "lang_skin_veteranIron", "lang_skin_ivorySerenity", "lang_skin_neonTemple",
										  "lang_skin_tripleAperture", "lang_skin_halfLit", "lang_skin_furnaceFrown", "lang_skin_pressureMask",
										  "lang_skin_crosshairEye", "lang_skin_copperSmile", "lang_skin_twinShutters", "lang_skin_porcelainFault",
										  "lang_skin_brassMonocle"};
		inline std::string displayName(const std::string& name)
		{
			for (int i = 0; i < FACE_COUNT; ++i)
				if (name == FACES[i])
					return FACE_NAMES[i];
			return name;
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

		// The skin drawn for name, and the cl_skin kept at start: a name that is no face (a BV2 skin of v0.0.6 and older,
		// an unknown or invalid name) is the default face, so a peer can't make the game open a file outside main/skins/
		inline std::string drawnName(const std::string& name)
		{
			return isFace(name) ? name : DEFAULT_SKIN;
		}

		// Face of a new server bot: a random one (roll, e.g. rand()) among the faces no other bot wears (taken holds
		// their FACES indexes), or among all once every face is worn
		inline int pickFace(const std::vector<int>& taken, int roll)
		{
			std::vector<int> free;
			for (int i = 0; i < FACE_COUNT; ++i)
			{
				bool used = false;
				for (int t : taken)
					used = used || t == i;
				if (!used)
					free.push_back(i);
			}
			if (roll < 0)
				roll = -(roll + 1);
			return free.empty() ? roll % FACE_COUNT : free[(size_t)roll % free.size()];
		}

		// Skin name of a FACES index (wraps, so any int is safe)
		inline const char* faceSkin(int face)
		{
			return FACES[(face % FACE_COUNT + FACE_COUNT) % FACE_COUNT];
		}

		// Team red the skins are painted in (design/tools/export_assets.py RED); its brightness is the recolour's 1.0
		const float PAINT_RED[3] = {232.0f, 52.0f, 58.0f};
		// Team colours on the mask, 0..1 (the export preview's blue; the red the art is painted in)
		const float TEAM_RED[3] = {232.0f / 255.0f, 52.0f / 255.0f, 58.0f / 255.0f};
		const float TEAM_BLUE[3] = {47.0f / 255.0f, 123.0f / 255.0f, 255.0f / 255.0f};

		inline unsigned char toByte(double v)
		{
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
					// colour went through 0..1 floats: the epsilon keeps 47/255*255 at 47, as the export's 0..255 maths
					const double v = std::floor(lum * colour[c] * 255.0 + 1e-3);
					px[c] = toByte(v);
				}
			}
			return true;
		}
	}
}

#endif
