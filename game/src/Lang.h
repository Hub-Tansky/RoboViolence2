// Language files (ADR 0011, ADR ROBO-317): gettext PO with en.pot as the English source, English fallback per key
// and per plural form, named placeholders, colour tags, and the OS language picked when languageFile is empty. Texts
// come out in the font's byte encoding (CFont glyphs 32-255, colour codes 1-9).
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace lang
{
	typedef std::map<std::string, std::string> Texts; // key (lang_*) -> text

	// A msgid_plural entry: English one/other forms, and the translation's forms in its Plural-Forms order ("" =
	// untranslated, English shown for that form)
	struct Plural
	{
		std::vector<std::string> english, forms;
	};

	struct Catalog
	{
		Texts texts;
		std::map<std::string, Plural> plurals;
		std::string rule = "n != 1"; // Plural-Forms "plural=" expression of the translation
	};

	// PO text. source (en.pot): each keyed msgid (and msgid_plural) is an English text. Otherwise each msgstr (or
	// msgstr[n]) replaces the English of a key out already has, if its {placeholders} match; Plural-Forms sets
	// out.rule. Colour tags ({blue}, {reset}, ...) become the font's colour bytes. allGlyphs (optional) is set to false
	// when a translation uses a character the font lacks, which shows as '?'
	bool parsePo(const std::string& text, Catalog& out, bool* allGlyphs, bool source = false);
	bool readPo(const std::string& path, Catalog& out, bool* allGlyphs, bool source = false);
	// The file for the OS locales ("ll_CC" or "ll", most preferred first): <dir>ll_CC.po, then <dir>ll.po, each name in
	// every dir in order (the package's, then the player's data), skipping a PO the font can't render; "" (English)
	// when none exists or an English locale comes first. dirs[0] holds en.pot.
	std::string pickFile(const std::vector<std::string> & dirs, const std::vector<std::string> & locales);
	// The saved languageFile to use: "" (the OS language) for a .lang path, the format before ROBO-317, so old
	// configs follow the OS (PNS-47)
	std::string savedFile(const std::string & languageFile);
	// The languages a player can pick (ROBO-021): en.pot (English; as a languageFile it reads as an empty translation)
	// and each <ll>[_<CC>].po in dirs (the first folder wins for a name), as (path, its own name from
	// lang_options_languageName, or the file name when untranslated), sorted by name
	std::vector<std::pair<std::string, std::string>> languages(const std::vector<std::string>& dirs);
	// The Language field's next languageFile (ROBO-021): files are the choices after "" (System default), as saved;
	// step +1 or -1 wraps around; an unknown current counts as ""
	std::string nextLanguageFile(const std::string& current, const std::vector<std::string>& files, int step);
	// <dir>en.pot, then file ("" for none) on top of it, so a key the file lacks stays English
	bool load(const std::string& dir, const std::string& file, Catalog& out);

	// The plural form index of a Plural-Forms expression for n; -1 if the expression is malformed
	int pluralIndex(const std::string& rule, long n);
	// The sorted {placeholder} names of a text, colour tags left out, one per line
	std::string placeholders(const std::string& text);
	// text with each {name} replaced by its value; unknown names stay as written
	typedef std::vector<std::pair<std::string, std::string>> Args;
	std::string format(const std::string& text, const Args& args);

	// The catalog tr() and trn() read (GameVar::reloadLanguage sets it)
	// The current text of key; the key itself if no file has it. Valid until the next use() (a language change): copy it
	// The current text of key; the key itself if no file has it
	const char* tr(const char* key);
	// The current text of key; null if en.pot lacks it
	const char* find(const char* key);
	// The plural form of key for n, with {n} and args filled in
	std::string trn(const char* key, long n, const Args& args = Args());
}
