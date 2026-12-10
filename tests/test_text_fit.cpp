// ROBO-264, ROBO-265: text fit for a replacement TTF font (Teko, the new art's font). Every English menu and HUD string in
// en.pot, plus the numbers the HUD draws, may be at most 20 % wider than with BV2's babo.tga (owner 2026-11-24: accept
// longer text, the layout stays), and every font byte must bake a glyph, its own or the plain letter babo.tga draws for
// it (the characters translations may use). No GL context needed.
// Usage: test_text_fit <en.pot> <font.ttf>...
#include "FontCodes.h"
#include "babo_widths.h"
#include "dkf_ttf.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

static int g_fail = 0;
static const float WIDTH_BUDGET = 1.20f; // most a string may grow over its babo.tga width (ROBO-265)

// Width in line heights of the printable bytes of `text` with babo.tga's widths (font bytes 32 to 159)
static float baboWidth(const std::string& text)
{
	float w = 0;
	for (unsigned char c : text)
		if (c >= 32 && c < bv2::FONT_BV2_BYTE_END)
			w += BABO_WIDTH_64THS[c - 32] / 64.0f;
	return w;
}

static float bakedWidth(const bv2::BakedFont& f, const std::string& text)
{
	float w = 0;
	for (unsigned char c : text)
		if (c >= 32 && c < bv2::FONT_BV2_BYTE_END)
			w += f.glyphs[c].w;
	return w;
}

// The English texts of en.pot (`msgid "..."`, `msgid_plural "..."`, colour tags dropped), plus strings the HUD
// builds itself. Only keys drawn on screens laid out for babo.tga: BV2's (`lang_name`, no area) and the HUD and
// scoreboard ones (`lang_hud_`, `lang_scoreboard_`). Other area keys (`lang_options_x`, ROBO-021) are the new GUI's,
// drawn by UiKit at mock-up sizes; ROBO-319 checks them per box.
static std::vector<std::string> strings(const char* pot)
{
	static const char* const TAGS[] = {"{blue}", "{green}", "{cyan}", "{red}", "{pink}", "{orange}", "{grey}", "{reset}", "{yellow}"};
	std::vector<std::string> out = {"0123456789", "100", "-999", "99:59"};
	std::ifstream in(pot);
	bool legacy = false;
	for (std::string line; std::getline(in, line);)
	{
		if (line.rfind("msgctxt \"lang_", 0) == 0)
			legacy = line.find('_', 14) == std::string::npos || line.rfind("msgctxt \"lang_hud_", 0) == 0 ||
					 line.rfind("msgctxt \"lang_scoreboard_", 0) == 0;
		const size_t open = line.find(" \"");
		if (!legacy || (line.rfind("msgid ", 0) != 0 && line.rfind("msgid_plural ", 0) != 0) || line.size() < open + 4)
			continue; // the header's empty msgid too
		std::string text = line.substr(open + 2, line.size() - open - 3);
		for (const char* tag : TAGS)
			for (size_t at; (at = text.find(tag)) != std::string::npos;)
				text.erase(at, strlen(tag));
		out.push_back(text);
	}
	return out;
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		std::printf("usage: test_text_fit <en.pot> <font.ttf>...\n");
		return 2;
	}
	const std::vector<std::string> texts = strings(argv[1]);
	if (texts.size() < 100)
	{
		std::printf("FAIL: only %zu strings read from %s\n", texts.size(), argv[1]);
		return 1;
	}
	for (int i = 2; i < argc; ++i)
	{
		bv2::BakedFont f;
		if (!bv2::bakeTtfFile(argv[i], 64, f))
		{
			std::printf("FAIL: %s didn't bake\n", argv[i]);
			g_fail = 1;
			continue;
		}
		for (int b = 33; b < bv2::FONT_FIRST_BYTE + bv2::FONT_BYTE_COUNT; ++b)
			if (b != 127 && bv2::fontByteCodepoint(b) && !f.glyphs[b].present) // 127 is DEL, no glyph
			{
				std::printf("FAIL: %s has no glyph or plain letter for U+%04X (font byte %d)\n", argv[i], bv2::fontByteCodepoint(b), b);
				g_fail = 1;
			}
		// Teko has no Ľ (U+013D): it draws the plain L, as babo.tga does
		const bv2::BakedGlyph &lCaron = f.glyphs[bv2::fontByteFor(0x13D)], &l = f.glyphs['L'];
		if (!lCaron.present || lCaron.w != l.w)
		{
			std::printf("FAIL: %s: U+013D doesn't draw as plain L\n", argv[i]);
			g_fail = 1;
		}
		float widest = 0;
		for (const std::string& t : texts)
		{
			const float baked = bakedWidth(f, t), babo = baboWidth(t);
			widest = baked / babo > widest ? baked / babo : widest;
			if (baked > babo * WIDTH_BUDGET + 0.01f)
			{
				std::printf("FAIL: %s: \"%s\" is %.2f line heights wide, %.2f with babo.tga (budget %.0f %%)\n", argv[i], t.c_str(),
							baked, babo, WIDTH_BUDGET * 100);
				g_fail = 1;
			}
		}
		std::printf("%s: %zu strings, widest %.0f %% of the babo.tga width\n", argv[i], texts.size(), widest * 100);
	}
	if (!g_fail)
		std::printf("ok: every string fits the budget\n");
	return g_fail;
}
