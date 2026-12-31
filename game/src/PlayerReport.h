// Reporting a player by email (ROBO-150, ADR ROBO-150): what a report holds, the email made from it, and how the report and
// rules dialogs react to keys and choices. Plain C++, no window or SDL, so tests/test_player_report.cpp drives it;
// ReportScreen draws it. Texts are font bytes (FontCodes.h) until bodyText, which is UTF-8.
#pragma once

#include "dki.h"

#include <ctime>
#include <string>
#include <vector>

namespace report
{
	inline constexpr const char* ADDRESS = "roboviolence+playerreports@gmail.com";
	inline constexpr const char* SUBJECT = "Robo Violence 2 report";
	inline constexpr int VISIBLE_ROWS = 10;

	// Copies taken when a report opens: a player who leaves or renames later doesn't change it. No slots, no addresses.
	struct Snapshot
	{
		std::vector<std::string> players; // everyone but the reporter
		std::string reporter, server, map;
		std::string time; // UTC
	};

	// A name without colour codes, team marks and other control characters, "?" when nothing is left
	std::string clean(const std::string& name);
	std::string utcTime(std::time_t when); // YYYY-MM-DD HH:MM:SS UTC

	const int NOBODY = -1; // nothing chosen yet
	const int OTHER = -2; // "Other player or content"

	// The email's text for a chosen row or OTHER, UTF-8 with \n line breaks; empty for NOBODY
	std::string bodyText(const Snapshot& snapshot, int choice);
	// mailto: link to ADDRESS with that body (RFC 6068)
	std::string mailLink(const std::string& body);

	enum View
	{
		CLOSED,
		REPORT,
		RULES
	};

	// What keyboard focus can be on
	enum Control
	{
		HEADING,
		RULES_LINK,
		ROW,
		OTHER_ROW,
		COPY_ADDRESS,
		BACK,
		COPY_DETAILS,
		OPEN_EMAIL
	};

	struct Focus
	{
		Control control = HEADING;
		int row = 0; // for ROW
		bool operator==(const Focus& other) const { return control == other.control && (control != ROW || row == other.row); }
	};

	enum Key
	{
		KEY_NEXT, // Tab
		KEY_PREVIOUS, // Shift+Tab
		KEY_UP,
		KEY_DOWN,
		KEY_HOME,
		KEY_END,
		KEY_ENTER
	};

	// What Tab does with these states of the Shift keys (dki.h); the tick that lets go (DKI_UP) no longer counts
	inline Key tabKey(int leftShift, int rightShift)
	{
		const auto held = [](int state)
		{ return state == DKI_DOWN || state == DKI_HOLD; };
		return held(leftShift) || held(rightShift) ? KEY_PREVIOUS : KEY_NEXT;
	}

	// What the game has to do after a key or click
	enum Action
	{
		NOTHING,
		DO_COPY_ADDRESS,
		DO_COPY_DETAILS,
		DO_OPEN_EMAIL
	};

	class Flow
	{
	public:
		View view = CLOSED;
		Snapshot snapshot;
		int choice = NOBODY;
		Focus focus;
		float scroll = 0; // rows above the list's top edge

		void openReport(const Snapshot& taken);
		void back(); // one level: rules over a report return to it as it was; else closed, and the report is dropped
		void close();

		bool enabled(Control control) const;
		Action activate(const Focus& what); // Enter on it, or a click
		Action key(Key pressed);
		void scrollTo(float rows); // clamped to the list

	private:
		std::vector<Focus> order() const; // Tab order of the open dialog
		void focusRow(int row); // counts OTHER_ROW as the last one, wraps around
		void show(View next, Control focused);
	};
}
