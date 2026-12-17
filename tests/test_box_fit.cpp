// ROBO-319: every text drawn in a fixed box (en.pot `#. box: B px, font S px F[ upper]`, written by tools/lang-kit.py,
// ROBO-318) fits that box in English and in each translation, measured with the interface fonts as the UI kit bakes
// them. The kit shrinks or cuts a label that doesn't fit (game/src/UiKit.cpp fitText); this test still fails on it,
// unless the owner accepted that exact text (ROBO-356): --accepted names a PO file whose msgctxt is `<catalog> <key>` and
// msgid the accepted text, so a changed text is checked again; an entry that matches no overrun fails.
// No GL context needed.
// Usage: test_box_fit <en.pot> <font id>=<font.ttf>... [--accepted <file>] [--] <translation.po>...
#include "FontCodes.h"
#include "Lang.h"
#include "dkf_ttf.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace
{
	struct Box
	{
		float width = 0, size = 0;
		std::string font;
		bool upper = false;
	};

	// key -> box, from the `#. box:` line above each msgctxt
	std::map<std::string, Box> readBoxes(const char* pot)
	{
		std::map<std::string, Box> out;
		std::ifstream in(pot);
		Box pending;
		bool have = false;
		for (std::string line; std::getline(in, line);)
		{
			int width = 0, size = 0;
			char font[32] = {}, upper[8] = {};
			const int fields = std::sscanf(line.c_str(), "#. box: %d px, font %d px %31s %7s", &width, &size, font, upper);
			if (line.rfind("#. box:", 0) == 0 && fields < 3)
			{
				std::printf("FAIL: %s: old or bad box line, rerun tools/lang-kit.py --write\n", line.c_str());
				out.clear();
				return out;
			}
			if (fields >= 3)
			{
				pending = {(float)width, (float)size, font, std::strcmp(upper, "upper") == 0};
				have = true;
			}
			else if (line.rfind("msgctxt \"", 0) == 0)
			{
				if (have)
					out[line.substr(9, line.size() - 10)] = pending;
				have = false;
			}
		}
		return out;
	}

	// "<catalog> <key>" -> accepted text (font bytes); emptied once it matched an overrun
	typedef std::map<std::string, std::string> Accepted;
	bool readAccepted(const char* path, Accepted& out)
	{
		lang::Catalog cat;
		if (!lang::readPo(path, cat, nullptr, true))
			return false;
		out = cat.texts;
		return true;
	}

	// 1080p pixels of a font-byte text at an em of `size`, as UiKit draws it (line height = size / em)
	float width(const bv2::BakedFont& f, const std::string& text, float size)
	{
		float w = 0;
		for (unsigned char c : text)
			if (c >= 32)
				w += f.glyphs[c].w;
		return w * size / f.em;
	}

	int check(const char* name, const lang::Catalog& cat, const std::map<std::string, Box>& boxes,
			  const std::map<std::string, bv2::BakedFont>& fonts, Accepted& accepted)
	{
		int bad = 0;
		for (const auto& kv : boxes)
		{
			const auto font = fonts.find(kv.second.font);
			if (font == fonts.end())
			{
				std::printf("FAIL: %s: no font %s given\n", kv.first.c_str(), kv.second.font.c_str());
				++bad;
				continue;
			}
			std::vector<std::string> texts;
			const auto t = cat.texts.find(kv.first);
			if (t != cat.texts.end())
				texts.push_back(t->second);
			const auto p = cat.plurals.find(kv.first);
			if (p != cat.plurals.end())
				for (const auto* forms : {&p->second.english, &p->second.forms})
					texts.insert(texts.end(), forms->begin(), forms->end());
			for (std::string text : texts)
			{
				if (text.empty())
					continue;
				const std::string original = text;
				if (kv.second.upper)
					bv2::upperFontText(&text[0]);
				const float w = width(font->second, text, kv.second.size);
				if (w > kv.second.width + 0.5f)
				{
					const auto ok = accepted.find(std::string(name) + " " + kv.first);
					if (ok != accepted.end() && ok->second == original)
					{
						std::printf("accepted: %s: %s is %.0f px wide in its %.0f px box\n", name, kv.first.c_str(), w,
									kv.second.width);
						ok->second.clear(); // used
						continue;
					}
					std::printf("FAIL: %s: %s is %.0f px wide in its %.0f px box (font %s %.0f px)\n", name, kv.first.c_str(), w,
								kv.second.width, kv.second.font.c_str(), kv.second.size);
					++bad;
				}
			}
		}
		return bad;
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		std::printf("usage: test_box_fit <en.pot> <font id>=<font.ttf>... [--accepted <file>] [--] <translation.po>...\n");
		return 2;
	}
	const std::map<std::string, Box> boxes = readBoxes(argv[1]);
	if (boxes.size() < 10)
	{
		std::printf("FAIL: only %zu boxed keys in %s (tools/lang-kit.py --write)\n", boxes.size(), argv[1]);
		return 1;
	}
	std::map<std::string, bv2::BakedFont> fonts;
	std::vector<const char*> translations;
	Accepted accepted;
	for (int i = 2; i < argc; ++i)
	{
		const char* eq = std::strchr(argv[i], '=');
		if (std::strcmp(argv[i], "--") == 0)
			continue;
		if (std::strcmp(argv[i], "--accepted") == 0 && i + 1 < argc)
		{
			if (!readAccepted(argv[++i], accepted))
			{
				std::printf("FAIL: can't read %s\n", argv[i]);
				return 1;
			}
			continue;
		}
		if (!eq)
		{
			translations.push_back(argv[i]);
			continue;
		}
		bv2::BakedFont& f = fonts[std::string(argv[i], (size_t)(eq - argv[i]))];
		if (!bv2::bakeTtfFile(eq + 1, 64, f, false)) // the interface fonts keep their widths (ROBO-263)
		{
			std::printf("FAIL: %s didn't bake\n", eq + 1);
			return 1;
		}
	}
	lang::Catalog english;
	if (!lang::readPo(argv[1], english, nullptr, true))
	{
		std::printf("FAIL: can't read %s\n", argv[1]);
		return 1;
	}
	int bad = check("en.pot", english, boxes, fonts, accepted);
	for (const char* po : translations)
	{
		lang::Catalog cat = english; // the translation over English, as the game loads it
		if (!lang::readPo(po, cat, nullptr))
		{
			std::printf("FAIL: can't read %s\n", po);
			++bad;
			continue;
		}
		const char* slash = std::strrchr(po, '/');
		bad += check(slash ? slash + 1 : po, cat, boxes, fonts, accepted);
	}
	for (const auto& kv : accepted)
		if (!kv.second.empty())
		{
			std::printf("FAIL: accepted overrun %s matches no text: delete or update its entry\n", kv.first.c_str());
			++bad;
		}
	if (!bad)
		std::printf("ok: %zu boxed keys fit in English and %zu translations, %zu accepted overruns\n", boxes.size(),
					translations.size(), accepted.size());
	return bad ? 1 : 0;
}
