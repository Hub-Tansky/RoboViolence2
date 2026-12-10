#pragma once
// ROBO-310: text rules for HUD lines drawn with the TTF fonts. Colour codes are bytes below 32 (CFont display lists
// 1-9 set the colour); the old bitmap font drew { and } as blue and red team marks, the TTF fonts draw them as braces.

#include <cstring>
#include <string>

namespace ui
{
	// The text without colour codes (line breaks stay): an outline pass must not pick up a code's colour, or a coloured word (the cyan
	// " [bot]" tag) is drawn six times in its own colour around itself and reads as a glow
	inline std::string colourless(const char* s)
	{
		std::string out;
		for (; s && *s; ++s)
			if ((unsigned char)*s >= 32 || *s == '\n') // a line break stays one
				out += *s;
		return out;
	}

	// A chat line without its team mark: chat lines start with { or } and a colour code (Client.cpp sends "}\x4 "
	// before the name). Braces a player types in the message stay. An event line drops every brace (names carry
	// marks anywhere in it).
	inline std::string withoutTeamMarks(const char* s, bool event)
	{
		std::string out;
		if (!s)
			return out;
		if (!event && (s[0] == '{' || s[0] == '}') && s[1] && (unsigned char)s[1] < 32)
			++s;
		for (; *s; ++s)
			if (!event || (*s != '{' && *s != '}'))
				out += *s;
		return out;
	}

	// A console (~) line as drawn (ROBO-327). The chat tab follows the chat rule. On the events tab only kill lines
	// carry team marks (Player.cpp builds them around "-----> "); every other line is console output (command echo,
	// getvar, server info, player list) where a brace is text, so it stays.
	inline std::string consoleLine(const char* s, bool eventsTab)
	{
		if (!s)
			return std::string();
		if (eventsTab && !std::strstr(s, "-----> "))
			return std::string(s);
		return withoutTeamMarks(s, eventsTab);
	}
} // namespace ui
