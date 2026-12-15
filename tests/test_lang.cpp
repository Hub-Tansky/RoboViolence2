// Phase B step 13, ROBO-317: the PO parser, English fallback per key and per plural form, placeholders, colour tags,
// plural rules, OS locale matching and the glyph skip (game/src/Lang.cpp).
#include "FontCodes.h"
#include "Lang.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

static void writeFile(const std::string & path, const std::string & text)
{
	std::ofstream(path.c_str(), std::ios::binary) << text;
}

int main(int argc, char ** argv)
{
	int failures = 0;
	auto check = [&](bool ok, const char * what) { if (!ok) std::printf("FAIL %s\n", what), ++failures; };
	if (argc < 2) { std::printf("usage: test_lang <scratch dir>\n"); return 2; }
	std::string dir = std::string(argv[1]) + "/lang-";

	// The English source (en.pot): msgid and msgid_plural are the texts; header, comments, escapes, continuation lines,
	// CRLF, colour tags
	const std::string pot = "msgid \"\"\nmsgstr \"\"\n\"Content-Type: text/plain; charset=UTF-8\\n\"\n\n"
							"#. Main menu\nmsgctxt \"lang_a\"\nmsgid \"A {player}\"\nmsgstr \"\"\n\n"
							"msgctxt \"lang_b\"\r\nmsgid \"B \\\"q\\\" \"\r\n\"{red}x\\\\y\\n{reset}{bogus}\"\r\nmsgstr \"\"\r\n\n"
							"msgctxt \"lang_e\"\nmsgid \"E\"\nmsgstr \"\"\n\n"
							"msgctxt \"lang_k\"\nmsgid \"{n} kill\"\nmsgid_plural \"{n} kills\"\nmsgstr[0] \"\"\nmsgstr[1] \"\"\n";
	lang::Catalog en;
	check(lang::parsePo(pot, en, 0, true), "source parses");
	check(en.texts["lang_a"] == "A {player}" && en.texts["lang_e"] == "E", "msgid is the English text");
	check(en.texts["lang_b"] == "B \"q\" \x04x\\y\n\x08{bogus}", "escapes, continuation, CRLF; colour tags are bytes 1-9, other braces stay");
	check(en.plurals["lang_k"].english.size() == 2 && en.plurals["lang_k"].english[1] == "{n} kills" && !en.texts.count("lang_k"),
		  "msgid_plural entry: English one and other");
	check(en.rule == "n != 1", "English plural rule by default");

	// Translations over English: untranslated entries, entries without msgctxt and unknown keys skipped; Latin-1 and
	// Polish letters become font bytes
	lang::Catalog t = en;
	bool glyphs = false;
	check(lang::parsePo("msgctxt \"lang_a\"\nmsgid \"A {player}\"\nmsgstr \"{blue}\xc3\xa9t\xc3\xa9 {player}\"\n"
						"msgctxt \"lang_e\"\nmsgid \"E\"\nmsgstr \"\"\n\nmsgid \"C\"\nmsgstr \"c\"\n"
						"msgctxt \"lang_x\"\nmsgid \"X\"\nmsgstr \"x\"\n",
						t, &glyphs),
		  "PO parses");
	check(t.texts["lang_a"] == "\x01\x82t\x82 {player}" && glyphs, "translated, tag and e-acute (font byte 130)");
	check(t.texts["lang_e"] == "E" && t.texts.size() == 3, "untranslated keeps English; no msgctxt and unknown key skipped");
	// ROBO-321: a "#, fuzzy" entry (machine translation that failed a check or awaits review) shows English, also with
	// the flag right after the previous entry's msgstr and among other flags; the next entry is used again
	lang::Catalog fz = en;
	check(lang::parsePo("msgctxt \"lang_a\"\nmsgid \"A {player}\"\nmsgstr \"a {player}\"\n#, max-length:9, fuzzy\n"
						"msgctxt \"lang_e\"\nmsgid \"E\"\nmsgstr \"e\"\n\n#, fuzzy\nmsgctxt \"lang_k\"\nmsgid \"{n} kill\"\n"
						"msgid_plural \"{n} kills\"\nmsgstr[0] \"{n} z\"\nmsgstr[1] \"{n} zz\"\n\n#, max-length:3\n"
						"msgctxt \"lang_b\"\nmsgid \"B\"\nmsgstr \"b {bogus}\"\n",
						fz, 0),
		  "fuzzy PO parses");
	check(fz.texts["lang_a"] == "a {player}" && fz.texts["lang_e"] == "E" && fz.texts["lang_b"] == "b {bogus}",
		  "fuzzy entry keeps English; entries before and after are translated");
	check(fz.plurals["lang_k"].forms.empty(), "fuzzy plural entry keeps the English forms");
	lang::Catalog pl = en;
	check(lang::parsePo("msgctxt \"lang_e\"\nmsgid \"E\"\nmsgstr \"\xc5\x81\xc3\xb3"
						"d\xc5\xba\"\n",
						pl, &glyphs) &&
			  glyphs &&
			  pl.texts["lang_e"] == "\xb5\xa2"
									"d\xbc",
		  "Polish letters are font bytes 160-255 (ROBO-238, FontCodes.h)");
	lang::Catalog ru = en;
	check(lang::parsePo("msgctxt \"lang_e\"\nmsgid \"E\"\nmsgstr \"\xd0\x96x\"\n", ru, &glyphs) && !glyphs && ru.texts["lang_e"] == "?x",
		  "a letter without a glyph (Cyrillic) becomes '?'");

	// Placeholders: a translation may reorder them but must keep the same set, or English stays (ROBO-317)
	lang::Catalog r = {{{"two", "{old} is now {new}"}, {"one", "{player} joined"}, {"miss", "{player} joined"}}, {}, "n != 1"};
	check(lang::parsePo("msgctxt \"two\"\nmsgid \"x\"\nmsgstr \"{new} (was {old})\"\n"
						"msgctxt \"one\"\nmsgid \"{player} joined\"\nmsgstr \"{gracz} dolaczyl\"\n"
						"msgctxt \"miss\"\nmsgid \"{player} joined\"\nmsgstr \"Dolaczyl\"\n",
						r, 0),
		  "placeholder PO parses");
	check(r.texts["two"] == "{new} (was {old})", "reordered placeholders: translated");
	check(r.texts["one"] == "{player} joined" && r.texts["miss"] == "{player} joined", "renamed or dropped placeholder: English stays");
	check(lang::placeholders("{red}{b} {a}{b} {} {x y}") == "a\nb\n", "placeholder set: sorted, tags and non-names left out");
	check(lang::format("{a}-{b}-{a}-{c}", {{"a", "1"}, {"b", "{a}"}}) == "1-{a}-1-{c}", "format fills names once; unknown stay");

	// Rejected PO
	check(!lang::parsePo("msgctxt \"a\"\nmsgid \"A\"\nmsgstr \"unterminated\n", t, 0), "bad quote rejected");
	check(!lang::parsePo("msgctxt \"a\"\nmsgstr_x \"x\"\n", t, 0), "unknown keyword rejected");
	check(!lang::parsePo("\"orphan\"\n", t, 0), "continuation without a keyword rejected");
	check(!lang::parsePo("msgctxt \"a\"\nmsgid \"A\"\nmsgstr \"x\"\nmsgstr \"y\"\n", t, 0), "repeated keyword rejected");
	check(!lang::parsePo("msgctxt \"a\"\nmsgid \"A\"\nmsgstr \"x\\ty\"\n", t, 0), "\\t escape rejected");
	check(!lang::parsePo("msgctxt \"a\"\nmsgid \"A\"\nmsgstr \"x\\x4y\"\n", t, 0), "\\x colour escape rejected (tags instead)");
	check(!lang::parsePo("msgctxt \"a\"\nmsgid \"A\"\nmsgstr \"x\ty\"\n", t, 0), "raw tab rejected");
	check(!lang::parsePo("msgctxt \"a\"\nmsgid \"A\"\nmsgstr \"x\x02y\"\n", t, 0), "raw colour byte rejected");
	check(!lang::parsePo("msgctxt \"a\"\nmsgid \"A\"\nmsgid_plural \"B\"\nmsgstr[1] \"x\"\n", t, 0), "msgstr[n] out of order rejected");
	check(!lang::parsePo("msgctxt \"a\"\nmsgid \"A\"\nmsgstr[0] \"x\"\n", t, 0), "msgstr[0] without msgid_plural rejected");
	check(!lang::parsePo("msgctxt \"a\"\nmsgid_plural \"B\"\nmsgid \"A\"\nmsgstr \"x\"\n", t, 0), "msgid_plural before msgid rejected");

	// Plural rules (CLDR via Plural-Forms): en, pl, ru, ja; a malformed rule is -1
	const char* PL = "(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<12 || n%100>14) ? 1 : 2)";
	const char* RU = "(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2)";
	check(lang::pluralIndex("n != 1", 1) == 0 && lang::pluralIndex("n != 1", 0) == 1 && lang::pluralIndex("(n != 1)", 2) == 1, "en");
	check(lang::pluralIndex(PL, 1) == 0 && lang::pluralIndex(PL, 3) == 1 && lang::pluralIndex(PL, 5) == 2 &&
			  lang::pluralIndex(PL, 12) == 2 && lang::pluralIndex(PL, 22) == 1 && lang::pluralIndex(PL, 21) == 2,
		  "pl");
	check(lang::pluralIndex(RU, 1) == 0 && lang::pluralIndex(RU, 21) == 0 && lang::pluralIndex(RU, 11) == 2 &&
			  lang::pluralIndex(RU, 3) == 1 && lang::pluralIndex(RU, 13) == 2 && lang::pluralIndex(RU, 5) == 2,
		  "ru");
	check(lang::pluralIndex("0", 1) == 0 && lang::pluralIndex("0", 7) == 0, "ja");
	check(lang::pluralIndex("n %", 1) < 0 && lang::pluralIndex("n ? 1", 1) < 0 && lang::pluralIndex("x", 1) < 0 &&
			  lang::pluralIndex("n % 0", 1) < 0 && lang::pluralIndex("(n", 1) < 0 && lang::pluralIndex("!n", 0) == 1,
		  "malformed rules");

	// A translation's plural forms in its own order; a missing or bad form falls back to English for that count
	lang::Catalog pk = en;
	check(lang::parsePo(std::string("msgid \"\"\nmsgstr \"Plural-Forms: nplurals=3; plural=") + PL + ";\\n\"\n\n"
																									 "msgctxt \"lang_k\"\nmsgid \"{n} kill\"\nmsgid_plural \"{n} kills\"\nmsgstr[0] \"{n} zab\"\nmsgstr[1] \"\"\nmsgstr[2] \"{x} zabojstw\"\n",
						pk, 0),
		  "plural PO parses");
	check(pk.rule == PL, "Plural-Forms sets the rule");
	lang::use(pk);
	check(lang::trn("lang_k", 1) == "1 zab", "translated form");
	check(lang::trn("lang_k", 3) == "3 kills" && lang::trn("lang_k", 5) == "5 kills", "empty or bad form: English");
	check(lang::trn("lang_none", 2) == "lang_none", "unknown plural key shows the key");
	lang::use(en);
	check(lang::trn("lang_k", 1, {{"x", "y"}}) == "1 kill" && lang::trn("lang_k", 0) == "0 kills", "English forms");
	check(std::string(lang::tr("lang_a")) == "A {player}" && std::string(lang::tr("lang_zz")) == "lang_zz", "tr: text or the key");
	check(lang::find("lang_a") && !lang::find("lang_zz"), "find: null for a key en.pot lacks (GameVar leaves that member empty)");

	// FontCodes.h (ADR 0067): every glyph byte maps to one code point and back, babo.tga's fallback letters are ASCII,
	// and typed letters become font bytes (ROBO-238)
	for (int b = bv2::FONT_FIRST_BYTE; b < bv2::FONT_FIRST_BYTE + bv2::FONT_BYTE_COUNT; ++b)
		if (b != 127 && bv2::fontByteFor(bv2::fontByteCodepoint(b)) != b)
			std::printf("FAIL byte %i does not round-trip\n", b), ++failures;
	bool plainOk = true;
	for (const bv2::FontExtraLetter& e : bv2::FONT_EXTRA)
		plainOk = plainOk && e.plain > 32 && e.plain < 127;
	check(plainOk, "every extra letter's plain letter is printable ASCII");
	check(bv2::typedFontByte('A') == 'A' && bv2::typedFontByte(0xE9) == 130 && bv2::typedFontByte(0xF1) == 165 && bv2::typedFontByte(0x142) == 182, "typed A, e-acute, n-tilde and l-stroke are font bytes");
	check(bv2::typedFontByte(0x219) == (unsigned)bv2::fontByteFor(0x15F) && bv2::typedFontByte(0x21A) == (unsigned)bv2::fontByteFor(0x162),
		  "Romanian comma-below letters type as the cedilla ones");
	check(bv2::typedFontByte(8) == 0 && bv2::typedFontByte(127) == 0 && bv2::typedFontByte(0x416) == 0,
		  "control characters and letters without a glyph are dropped");
	check(bv2::fontTextToLatin1(std::string("ba") + (char)165 + "o " + (char)130 + (char)182) == "ba\xf1o \xe9?",
		  "a typed path goes back to Latin-1 (ADR 0042)");

	// en.pot and the English fallback: en.pot first, the chosen file on top
	writeFile(dir + "en.pot", "msgctxt \"lang_a\"\nmsgid \"Apple\"\nmsgstr \"\"\nmsgctxt \"lang_b\"\nmsgid \"Bee\"\nmsgstr \"\"\n");
	writeFile(dir + "de.po", "msgctxt \"lang_a\"\nmsgid \"Apple\"\nmsgstr \"Apfel\"\n");
	writeFile(dir + "ja.po", "msgctxt \"lang_a\"\nmsgid \"Apple\"\nmsgstr \"\xe3\x82\xa2\"\n");
	writeFile(dir + "pl.po", "msgctxt \"lang_a\"\nmsgid \"Apple\"\nmsgstr \"Jablko\"\n");
	lang::Catalog def;
	check(lang::load(dir, "", def) && def.texts["lang_a"] == "Apple", "English alone");
	lang::Catalog de;
	check(lang::load(dir, dir + "de.po", de) && de.texts["lang_a"] == "Apfel" && de.texts["lang_b"] == "Bee", "PO over English");
	lang::Catalog ja;
	check(lang::load(dir, dir + "ja.po", ja) && ja.texts["lang_a"] == "?", "a PO set by hand loads without glyphs");
	lang::Catalog none;
	check(!lang::load(dir, dir + "xx.po", none), "a missing file fails");

	// Locale matching: exact ll_CC, then ll, in preference order; a PO without glyphs is skipped
	writeFile(dir + "pl_PL.po", "msgctxt \"lang_a\"\nmsgid \"Apple\"\nmsgstr \"PL\"\n");
	check(lang::pickFile({dir}, {"pl_PL", "de"}) == dir + "pl_PL.po", "exact ll_CC first");
	check(lang::pickFile({dir}, {"de_AT"}) == dir + "de.po", "ll when ll_CC is missing");
	check(lang::pickFile({dir}, {"ja_JP", "pl_CA"}) == dir + "pl.po", "PO without glyphs skipped");
	check(lang::pickFile({dir}, {"en_US", "de"}).empty() && lang::pickFile({dir}, {"en", "de"}).empty(), "English preferred stays English");
	check(lang::pickFile({dir}, {"xx"}).empty() && lang::pickFile({dir}, {}).empty(), "unknown locale: English");

	// Several folders (package, then player's data): a name in an earlier folder wins, a later folder fills gaps
	const std::string data = dir + "data/";
	std::filesystem::create_directories(data);
	writeFile(data + "nl.po", "msgctxt \"lang_a\"\nmsgid \"Apple\"\nmsgstr \"Appel\"\n");
	writeFile(data + "de.po", "msgctxt \"lang_a\"\nmsgid \"Apple\"\nmsgstr \"Apfel2\"\n");
	check(lang::pickFile({dir, data}, {"nl_NL"}) == data + "nl.po", "player's data fills a missing language");
	check(lang::pickFile({dir, data}, {"de"}) == dir + "de.po", "package wins over the player's data");
	check(lang::pickFile({dir, data}, {"nl", "de"}) == data + "nl.po", "locale order beats folder order");

	// ROBO-021: the picker's list: en.pot and every .po by its own name (lang_options_languageName), an untranslated name by file name,
	// a name in an earlier folder once, sorted by name
	const std::string pick = dir + "pick/", pickData = pick + "data/";
	std::filesystem::create_directories(pickData);
	writeFile(pick + "en.pot", "msgctxt \"lang_options_languageName\"\nmsgid \"English\"\nmsgstr \"\"\n");
	writeFile(pick + "pl.po", "msgctxt \"lang_options_languageName\"\nmsgid \"English\"\nmsgstr \"Polski\"\n");
	writeFile(pick + "de.po", "msgctxt \"lang_options_languageName\"\nmsgid \"English\"\nmsgstr \"Deutsch\"\n");
	writeFile(pick + "nl.po", "msgctxt \"lang_options_languageName\"\nmsgid \"English\"\nmsgstr \"\"\n");
	writeFile(pick + "bad.po", "msgctxt \"lang_a\"\nmsgstr \"no msgid end\n");
	writeFile(pickData + "de.po", "msgctxt \"lang_options_languageName\"\nmsgid \"English\"\nmsgstr \"Deutsch (data)\"\n");
	writeFile(pickData + "cs.po", "msgctxt \"lang_options_languageName\"\nmsgid \"English\"\nmsgstr \"\xc4\x8c"
								  "e\xc5\xa1tina\"\n");
	std::string list;
	for (const auto& p : lang::languages({pick, pickData}))
		list += p.second + "=" + p.first.substr(pick.size()) + ";";
	// ROBO-021: button labels and titles upper-case Polish and Czech letters; colour bytes, digits and ß stay
	{
		auto fb = [](unsigned int c)
		{ return std::string(1, (char)bv2::fontByteFor(c)); };
		std::string text = "\x04od" + fb(0x15B) + "wie" + fb(0x17C) + " " + fb(0x142) + fb(0x17A) + fb(0x159) + fb(0xDF) + "1";
		bv2::upperFontText(&text[0]);
		check(text == "\x04OD" + fb(0x15A) + "WIE" + fb(0x17B) + " " + fb(0x141) + fb(0x179) + fb(0x158) + fb(0xDF) + "1", "upperFontText");
	}
	const std::string czech = std::string(1, (char)bv2::fontByteFor(0x10C)) + "e" + (char)bv2::fontByteFor(0x161) + "tina";
	check(list == "Deutsch=de.po;English=en.pot;Polski=pl.po;nl=nl.po;" + czech + "=data/cs.po;",
		  "language list by own name, English included, package first, bad PO left out");
	lang::Catalog forcedEnglish;
	check(lang::load(pick, pick + "en.pot", forcedEnglish) && forcedEnglish.texts["lang_options_languageName"] == "English",
		  "en.pot as the chosen file loads as English");
	// The Language field cycles System default ("") and each file, both ways; an unknown file counts as System default
	const std::vector<std::string> files = {"main/languages/de.po", "main/languages/pl.po"};
	check(lang::nextLanguageFile("", files, 1) == files[0] && lang::nextLanguageFile(files[0], files, 1) == files[1] &&
			  lang::nextLanguageFile(files[1], files, 1) == "" && lang::nextLanguageFile("", files, -1) == files[1] &&
			  lang::nextLanguageFile("main/languages/gone.po", files, 1) == files[0] && lang::nextLanguageFile("", {}, 1) == "",
		  "Language field cycle");

	// PNS-47, ROBO-317: a saved .lang path (the old format) follows the OS; anything else is kept
	check(lang::savedFile("main/languages/en.lang").empty() && lang::savedFile("main/languages/fr.lang").empty(), ".lang means the OS language");
	check(lang::savedFile("main/languages/fr.po") == "main/languages/fr.po" && lang::savedFile("").empty(), "other values kept");

	if (!failures) std::printf("ok: lang\n");
	return failures ? 1 : 0;
}
