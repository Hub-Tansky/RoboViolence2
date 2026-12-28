#include "Lang.h"

#include "FontCodes.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace lang
{
	namespace
	{
		// Colour tags for the font's colour bytes 1-9 (CFont display lists); {reset} is white, the default text colour
		const char* const TAGS[9] = {"blue", "green", "cyan", "red", "pink", "orange", "grey", "reset", "yellow"};

		int tagByte(const std::string& name)
		{
			for (int i = 0; i < 9; ++i)
				if (name == TAGS[i])
					return i + 1;
			return 0;
		}

		// UTF-8 to font bytes, colour tags to colour bytes; a character without a glyph (or a bad byte) becomes '?'
		// and clears ok
		std::string utf8ToFont(const std::string & s, bool & ok)
		{
			std::string out;
			for (size_t i = 0; i < s.size();)
			{
				if (s[i] == '{')
				{
					size_t end = s.find('}', i);
					int tag = end == std::string::npos ? 0 : tagByte(s.substr(i + 1, end - i - 1));
					if (tag)
					{
						out += (char)tag;
						i = end + 1;
						continue;
					}
				}
				unsigned char b = (unsigned char)s[i];
				int len = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 0;
				unsigned int c = len == 1 ? b : len == 2 ? (b & 0x1fu) : len == 3 ? (b & 0x0fu) : (b & 0x07u);
				for (int k = 1; k < len && i + k < s.size(); ++k)
					c = (c << 6) | ((unsigned char)s[i + k] & 0x3fu);
				int f = !len || i + len > s.size() ? -1 : c == '\n' ? '\n'
																	: bv2::fontByteFor(c);
				if (f < 0)
					ok = false;
				out += f < 0 ? '?' : (char)f;
				i += len ? len : 1;
			}
			return out;
		}

		// Appends a quoted PO string's content to out; false if it isn't one
		bool unquote(const std::string & s, std::string & out)
		{
			if (s.size() < 2 || s[0] != '"' || s[s.size() - 1] != '"')
				return false;
			for (size_t i = 1; i + 1 < s.size(); ++i)
			{
				char c = s[i];
				if ((unsigned char)c < 32 || c == '"')
					return false; // raw control bytes: colours are tags
				if (c == '\\')
				{
					c = s[++i];
					if (i + 1 >= s.size() || (c != 'n' && c != '"' && c != '\\'))
						return false;
					if (c == 'n')
						c = '\n';
				}
				out += c;
			}
			return true;
		}

		bool exists(const std::string & path)
		{
			std::ifstream f(path.c_str());
			return f.good();
		}

		// A Plural-Forms expression, parsed by recursive descent (C operators, as gettext's)
		struct Rule
		{
			const char* p;
			long n;
			bool ok;

			void space()
			{
				while (*p == ' ')
					++p;
			}
			bool eat(const char* op)
			{
				space();
				size_t len = strlen(op);
				if (strncmp(p, op, len) != 0)
					return false;
				if (len == 1 && strchr("<>=!&|", *op) && (p[1] == '=' || p[1] == *op) && !(*op == '!' && p[1] == '!'))
					return false; // "<" must not match "<=", "|" must not match "||"
				p += len;
				return true;
			}
			long primary()
			{
				space();
				if (eat("("))
				{
					long v = ternary();
					if (!eat(")"))
						ok = false;
					return v;
				}
				if (eat("!"))
					return !primary();
				if (*p == 'n')
				{
					++p;
					return n;
				}
				if (isdigit((unsigned char)*p))
					return strtol(p, (char**)&p, 10);
				ok = false;
				return 0;
			}
			long mul()
			{
				long v = primary();
				for (;;)
				{
					if (eat("*"))
						v *= primary();
					else if (eat("/") || eat("%"))
					{
						bool mod = p[-1] == '%';
						long d = primary();
						if (!d)
						{
							ok = false;
							return 0;
						}
						v = mod ? v % d : v / d;
					}
					else
						return v;
				}
			}
			long add()
			{
				long v = mul();
				for (;;)
					if (eat("+"))
						v += mul();
					else if (eat("-"))
						v -= mul();
					else
						return v;
			}
			long rel()
			{
				long v = add();
				for (;;)
					if (eat("<="))
						v = v <= add();
					else if (eat(">="))
						v = v >= add();
					else if (eat("<"))
						v = v < add();
					else if (eat(">"))
						v = v > add();
					else
						return v;
			}
			long eq()
			{
				long v = rel();
				for (;;)
					if (eat("=="))
						v = v == rel();
					else if (eat("!="))
						v = v != rel();
					else
						return v;
			}
			long land()
			{
				long v = eq();
				while (eat("&&"))
				{
					long r = eq();
					v = v && r;
				}
				return v;
			}
			long lor()
			{
				long v = land();
				while (eat("||"))
				{
					long r = land();
					v = v || r;
				}
				return v;
			}
			long ternary()
			{
				long c = lor();
				if (!eat("?"))
					return c;
				long a = ternary();
				if (!eat(":"))
					ok = false;
				long b = ternary();
				return c ? a : b;
			}
		};

		// The "plural=" expression of a PO header's Plural-Forms line, "" if none
		std::string headerRule(const std::string& header)
		{
			size_t at = header.find("Plural-Forms:");
			at = at == std::string::npos ? at : header.find("plural=", at);
			if (at == std::string::npos)
				return "";
			at += 7;
			size_t end = header.find_first_of(";\n", at);
			return header.substr(at, end == std::string::npos ? std::string::npos : end - at);
		}

		Catalog g_current;
	}

	int pluralIndex(const std::string& rule, long n)
	{
		Rule r = {rule.c_str(), n, true};
		long v = r.ternary();
		r.space();
		return r.ok && !*r.p && v >= 0 ? (int)v : -1;
	}

	std::string placeholders(const std::string& text)
	{
		std::set<std::string> names;
		for (size_t i = text.find('{'); i != std::string::npos; i = text.find('{', i + 1))
		{
			size_t end = text.find('}', i);
			if (end == std::string::npos)
				break;
			std::string name = text.substr(i + 1, end - i - 1);
			if (!name.empty() && name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == std::string::npos && !tagByte(name))
				names.insert(name);
		}
		std::string out;
		for (const std::string& name : names)
			out += name + '\n';
		return out;
	}

	std::string format(const std::string& text, const Args& args)
	{
		std::string out;
		for (size_t i = 0; i < text.size(); ++i)
		{
			bool done = false;
			if (text[i] == '{')
				for (const auto& a : args)
					if (text.compare(i + 1, a.first.size(), a.first) == 0 && text.compare(i + 1 + a.first.size(), 1, "}") == 0)
					{
						out += a.second;
						i += a.first.size() + 1;
						done = true;
						break;
					}
			if (!done)
				out += text[i];
		}
		return out;
	}

	bool parsePo(const std::string& text, Catalog& out, bool* allGlyphs, bool source)
	{
		// msgctxt (the key), msgid (English), msgid_plural, msgstr or msgstr[n]
		std::string ctxt, id, idPlural;
		std::vector<std::string> strs;
		bool seenCtxt = false, seenId = false, seenPlural = false, seenStr = false;
		bool fuzzy = false; // "#, fuzzy": machine text that failed a check or awaits review shows English (ROBO-321)
		std::string* cur = 0;
		bool ok = true;
		auto flush = [&]()
		{
			if (!seenCtxt && id.empty() && !strs.empty() && !source)
			{
				std::string rule = headerRule(strs[0]);
				if (!rule.empty())
					out.rule = rule;
			}
			if (seenCtxt && source)
			{
				if (seenPlural)
					out.plurals[ctxt].english = {utf8ToFont(id, ok), utf8ToFont(idPlural, ok)};
				else
					out.texts[ctxt] = utf8ToFont(id, ok);
			}
			else if (seenCtxt && seenPlural && !fuzzy)
			{
				// Each form may use only placeholders the English forms have (not its own msgid's); a bad form stays
				// untranslated
				std::map<std::string, Plural>::iterator en = out.plurals.find(ctxt);
				if (en != out.plurals.end())
				{
					std::string allowed = placeholders(en->second.english[0] + en->second.english[1]);
					en->second.forms.assign(strs.size(), "");
					for (size_t i = 0; i < strs.size(); ++i)
					{
						std::string names = placeholders(strs[i]);
						bool subset = true;
						for (size_t at = 0, end; (end = names.find('\n', at)) != std::string::npos; at = end + 1)
							subset = subset && allowed.find(names.substr(at, end - at + 1)) != std::string::npos;
						if (subset && !strs[i].empty())
							en->second.forms[i] = utf8ToFont(strs[i], ok);
					}
				}
			}
			else if (seenCtxt && !strs.empty() && !fuzzy)
			{
				// Only keys out already has (English), and only with the English text's placeholders (not its own
				// msgid's): the game fills in the English ones
				Texts::iterator en = out.texts.find(ctxt);
				if (en != out.texts.end() && !strs[0].empty() && placeholders(en->second) == placeholders(strs[0]))
					en->second = utf8ToFont(strs[0], ok);
			}
			ctxt.clear(), id.clear(), idPlural.clear(), strs.clear();
			seenCtxt = seenId = seenPlural = seenStr = fuzzy = false;
			cur = 0;
		};
		std::istringstream in(text);
		std::string line;
		while (std::getline(in, line))
		{
			if (!line.empty() && line[line.size() - 1] == '\r')
				line.erase(line.size() - 1);
			size_t start = line.find_first_not_of(" \t");
			if (start != std::string::npos && line.compare(start, 2, "#,") == 0)
			{
				if (seenStr)
					flush(); // a comment after a msgstr belongs to the next entry
				fuzzy = fuzzy || line.find("fuzzy", start) != std::string::npos;
			}
			if (start == std::string::npos || line[start] == '#')
				continue;
			line = line.substr(start);
			if (line[0] == '"')
			{
				if (!cur || !unquote(line, *cur))
					return false;
				continue;
			}
			size_t space = line.find(' ');
			if (space == std::string::npos)
				return false;
			std::string keyword = line.substr(0, space);
			bool* seen = keyword == "msgctxt" ? &seenCtxt : keyword == "msgid"		? &seenId
														: keyword == "msgid_plural" ? &seenPlural
																					: 0;
			if (!seen && keyword.compare(0, 6, "msgstr") == 0)
			{
				// msgstr, or msgstr[n] in order from 0
				std::string want = seenPlural ? "msgstr[" + std::to_string(strs.size()) + "]" : "msgstr";
				if (keyword != want || (!seenPlural && seenStr))
					return false;
				seenStr = true;
				strs.push_back("");
				cur = &strs.back();
			}
			else if (!seen)
				return false;
			else
			{
				if (seenStr && keyword != "msgid_plural")
					flush(); // msgctxt or msgid after a msgstr starts the next entry
				if (*seen || (seen == &seenPlural && (!seenId || seenStr)))
					return false; // a keyword twice in one entry, or msgid_plural out of place
				*seen = true;
				cur = keyword == "msgctxt" ? &ctxt : keyword == "msgid" ? &id
																		: &idPlural;
			}
			if (!unquote(line.substr(space + 1), *cur))
				return false;
		}
		flush();
		if (allGlyphs) *allGlyphs = ok;
		return true;
	}

	bool readPo(const std::string& path, Catalog& out, bool* allGlyphs, bool source)
	{
		std::ifstream f(path.c_str(), std::ios::binary);
		if (!f) return false;
		std::stringstream text;
		text << f.rdbuf();
		return !text.str().empty() && parsePo(text.str(), out, allGlyphs, source); // a folder reads as empty
	}

	std::string pickFile(const std::vector<std::string> & dirs, const std::vector<std::string> & locales)
	{
		Catalog english;
		readPo(dirs[0] + "en.pot", english, 0, true);
		for (size_t i = 0; i < locales.size(); ++i)
		{
			if (locales[i] == "en" || locales[i].compare(0, 3, "en_") == 0)
				return ""; // English comes first: en.pot is English
			std::vector<std::string> names(1, locales[i]);
			size_t us = locales[i].find('_');
			if (us != std::string::npos)
				names.push_back(locales[i].substr(0, us));
			for (size_t n = 0; n < names.size(); ++n)
				for (size_t d = 0; d < dirs.size(); ++d)
				{
					Catalog texts = english;
					bool glyphs = false;
					if (exists(dirs[d] + names[n] + ".po") && readPo(dirs[d] + names[n] + ".po", texts, &glyphs) && glyphs)
						return dirs[d] + names[n] + ".po";
				}
		}
		return "";
	}

	std::vector<std::pair<std::string, std::string>> languages(const std::vector<std::string>& dirs)
	{
		Catalog english;
		readPo(dirs[0] + "en.pot", english, 0, true);
		std::map<std::string, std::pair<std::string, std::string>> byFile;
		for (const std::string& dir : dirs)
		{
			std::error_code error;
			for (const auto& entry : std::filesystem::directory_iterator(dir, error))
			{
				const std::string file = entry.path().filename().string();
				const bool source = file == "en.pot"; // English, chosen over the OS language
				if ((entry.path().extension() != ".po" && !source) || byFile.count(file))
					continue;
				Catalog texts = english;
				if (!readPo(dir + file, texts, 0))
					continue;
				const std::string own = texts.texts["lang_options_languageName"];
				const bool named = source || (!own.empty() && own != english.texts["lang_options_languageName"]);
				byFile[file] = std::make_pair(dir + file, named ? own : file.substr(0, file.size() - 3));
			}
		}
		std::vector<std::pair<std::string, std::string>> out;
		for (const auto& f : byFile)
			out.push_back(f.second);
		std::sort(out.begin(), out.end(), [](const std::pair<std::string, std::string>& a, const std::pair<std::string, std::string>& b)
				  { return a.second < b.second; });
		return out;
	}

	std::string nextLanguageFile(const std::string& current, const std::vector<std::string>& files, int step)
	{
		const int count = (int)files.size() + 1;
		int at = 0;
		for (int i = 0; i < (int)files.size(); ++i)
			if (files[i] == current)
				at = i + 1;
		at = ((at + step) % count + count) % count;
		return at ? files[at - 1] : "";
	}

	std::string savedFile(const std::string & languageFile)
	{
		size_t n = languageFile.size();
		return n >= 5 && languageFile.compare(n - 5, 5, ".lang") == 0 ? "" : languageFile;
	}

	bool load(const std::string& dir, const std::string& file, Catalog& out)
	{
		if (!readPo(dir + "en.pot", out, 0, true))
			return false;
		return file.empty() || readPo(file, out, 0);
	}

	void use(const Catalog& catalog)
	{
		g_current = catalog;
	}

	const char* find(const char* key)
	{
		Texts::const_iterator it = g_current.texts.find(key);
		return it == g_current.texts.end() ? 0 : it->second.c_str();
	}

	const char* tr(const char* key)
	{
		const char* text = find(key);
		return text ? text : key;
	}

	std::string trn(const char* key, long n, const Args& args)
	{
		std::map<std::string, Plural>::const_iterator it = g_current.plurals.find(key);
		if (it == g_current.plurals.end())
			return key;
		const Plural& p = it->second;
		int i = pluralIndex(g_current.rule, n);
		std::string text = i >= 0 && i < (int)p.forms.size() && !p.forms[i].empty() ? p.forms[i] : p.english[n == 1 ? 0 : 1];
		Args all(1, std::make_pair(std::string("n"), std::to_string(n)));
		all.insert(all.end(), args.begin(), args.end());
		return format(text, all);
	}
}
