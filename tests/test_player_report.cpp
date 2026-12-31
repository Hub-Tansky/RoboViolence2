// ROBO-150: the report email (names cleaned, one fixed recipient, the link decodes to the copied text) and the report and
// rules dialogs' choices, focus and scrolling (game/src/PlayerReport.h), without a window, clipboard or mail app.
#include "FontCodes.h"
#include "Lang.h"
#include "PlayerReport.h"

#include <cstdio>
#include <string>

using namespace report;

namespace
{
	int failures = 0;

	void check(bool ok, const char* what)
	{
		if (!ok)
			std::printf("FAIL: %s\n", what), ++failures;
	}

	std::string decoded(const std::string& s)
	{
		std::string out;
		for (size_t i = 0; i < s.size(); ++i)
			if (s[i] == '%')
			{
				out += (char)std::stoi(s.substr(i + 1, 2), nullptr, 16);
				i += 2;
			}
			else
				out += s[i];
		return out;
	}

	std::string withoutReturns(const std::string& s)
	{
		std::string out;
		for (const char c : s)
			if (c != '\r')
				out += c;
		return out;
	}

	Snapshot match(int players)
	{
		Snapshot s;
		for (int i = 0; i < players; ++i)
			s.players.push_back("player" + std::to_string(i));
		s.reporter = "Rivet";
		s.server = "Foundry EU #2";
		s.map = "Foundry";
		s.time = utcTime(1798725579);
		return s;
	}

	bool at(const Flow& flow, Control control, int row = 0)
	{
		return flow.focus.control == control && (control != ROW || flow.focus.row == row);
	}

	Focus on(Control control, int row = 0)
	{
		Focus focus;
		focus.control = control;
		focus.row = row;
		return focus;
	}

	void email()
	{
		Snapshot s = match(1);
		s.players[0] = "Scrapper";
		check(s.time == "2026-12-31 13:59:39 UTC", "the time is written in UTC");
		check(bodyText(s, 0) == "What happened?\n\n\nReported player: Scrapper\nMy nickname: Rivet\nServer: Foundry EU #2\nMap: Foundry\n"
								"Report time: 2026-12-31 13:59:39 UTC",
			  "the approved text for a chosen player");
		const std::string other = bodyText(s, OTHER);
		check(other.find("Player name or content (if known):\nMy nickname: Rivet") != std::string::npos && other.find("Scrapper") == std::string::npos,
			  "the other choice names nobody");
		check(bodyText(s, NOBODY).empty(), "no choice, no text");

		// names as hostile as the game lets them be: colour codes, team marks, control characters, line breaks, URL syntax
		check(clean("\x03{Red\x01}\x7f\tBob ") == "RedBob", "colour codes, team marks and controls go");
		check(clean("a\r\nBcc: x@y.z") == "a  Bcc: x@y.z", "line breaks become spaces");
		check(clean("\x03 \x04") == "?" && clean("") == "?", "a name with nothing left still shows");
		const std::string lslash(1, (char)bv2::fontByteFor(0x142)), eacute(1, (char)bv2::fontByteFor(0xE9));
		s.players[0] = clean("M" + lslash + "ot & Co. + ? # 100% =");
		s.server = clean("Caf" + eacute + "&bcc=x@y.z\r\nTo: me");
		s.map = "{player}";
		const std::string body = bodyText(s, 0), link = mailLink(body);
		check(body.find("Reported player: M\xC5\x82ot & Co. + ? # 100% =\n") != std::string::npos, "names are UTF-8 in the text");
		check(body.find("Map: {player}") != std::string::npos, "a placeholder in a name is not filled in");
		const std::string start = "mailto:roboviolence%2Bplayerreports@gmail.com?subject=Robo%20Violence%202%20report&body=";
		check(link.compare(0, start.size(), start) == 0, "one fixed recipient and subject");
		const std::string encoded = link.substr(start.size());
		check(encoded.find_first_of("&?#+= \r\n@") == std::string::npos, "nothing in the text can add a header");
		check(encoded.find("%0D%0A") != std::string::npos && encoded.find("M%C5%82ot%20%26%20Co.%20%2B") != std::string::npos,
			  "line breaks, spaces and letters are encoded once, as RFC 6068 says");
		check(withoutReturns(decoded(encoded)) == body, "the draft holds the text that Copy details copies");
	}

	void choosing()
	{
		for (const int players : {0, 1, 10, 31})
		{
			Flow flow;
			flow.openReport(match(players));
			check(flow.view == REPORT && flow.choice == NOBODY && at(flow, HEADING), "a report opens with nothing chosen");
			check(flow.key(KEY_ENTER) == NOTHING && flow.choice == NOBODY, "Enter on opening chooses nothing");
			check(!flow.enabled(OPEN_EMAIL) && !flow.enabled(COPY_DETAILS) && flow.enabled(COPY_ADDRESS), "only the address can be copied yet");
			check(flow.activate(on(OPEN_EMAIL)) == NOTHING && flow.activate(on(COPY_DETAILS)) == NOTHING, "disabled buttons do nothing");
			flow.key(KEY_DOWN);
			check(at(flow, players ? ROW : OTHER_ROW) && flow.choice == NOBODY, "the first arrow moves into the list, focus alone chooses nothing");
			flow.key(KEY_ENTER);
			check(flow.choice == (players ? 0 : OTHER) && flow.enabled(OPEN_EMAIL) && flow.enabled(COPY_DETAILS), "Enter on a row chooses it");
			check(flow.activate(on(OPEN_EMAIL)) == DO_OPEN_EMAIL && flow.activate(on(COPY_DETAILS)) == DO_COPY_DETAILS && flow.activate(on(COPY_ADDRESS)) == DO_COPY_ADDRESS, "the three actions");
			flow.activate(on(OTHER_ROW));
			check(flow.choice == OTHER, "the other choice replaces a player");
			flow.back();
			check(flow.view == CLOSED && flow.snapshot.players.empty(), "closing drops the report");
		}
	}

	void moving()
	{
		Flow flow;
		flow.openReport(match(14));
		flow.key(KEY_UP);
		check(at(flow, ROW, 13) && flow.scroll == 4, "Up from the heading goes to the last name and shows it");
		flow.key(KEY_DOWN);
		check(at(flow, OTHER_ROW), "the other choice follows the last name");
		flow.key(KEY_DOWN);
		check(at(flow, ROW, 0) && flow.scroll == 0, "Down wraps to the first name");
		flow.key(KEY_UP);
		check(at(flow, OTHER_ROW), "Up wraps back");
		flow.key(KEY_HOME);
		check(at(flow, ROW, 0), "Home");
		flow.key(KEY_END);
		check(at(flow, ROW, 13), "End");
		flow.scrollTo(99);
		check(flow.scroll == 4, "scrolling stops at the end");
		flow.scrollTo(-1);
		check(flow.scroll == 0, "and at the start");
		flow.key(KEY_HOME);
		flow.scrollTo(.5f);
		check(at(flow, ROW, 0), "a name partly in view keeps the focus");
		flow.scrollTo(3);
		flow.key(KEY_ENTER);
		check(at(flow, HEADING) && flow.choice == NOBODY, "Enter doesn't choose a name scrolled out of view");
		flow.scrollTo(0);

		check(tabKey(DKI_NOTHING, DKI_NOTHING) == KEY_NEXT && tabKey(DKI_UP, DKI_UP) == KEY_NEXT, "Tab goes on, also in the tick that lets go of Shift");
		check(tabKey(DKI_DOWN, DKI_NOTHING) == KEY_PREVIOUS && tabKey(DKI_NOTHING, DKI_HOLD) == KEY_PREVIOUS, "Tab goes back with either Shift down");

		flow.openReport(match(2));
		flow.key(KEY_PREVIOUS);
		check(at(flow, BACK), "Shift+Tab from the heading goes to the last usable control");
		flow.key(KEY_NEXT);
		check(at(flow, RULES_LINK), "Tab wraps");
		const Control stops[] = {ROW, ROW, OTHER_ROW, COPY_ADDRESS, BACK, RULES_LINK};
		bool inOrder = true;
		for (const Control stop : stops)
		{
			flow.key(KEY_NEXT);
			inOrder = inOrder && flow.focus.control == stop;
		}
		check(inOrder, "Tab skips the disabled buttons");
		flow.activate(on(ROW, 1));
		flow.key(KEY_PREVIOUS);
		flow.key(KEY_PREVIOUS);
		flow.key(KEY_PREVIOUS);
		check(at(flow, OPEN_EMAIL), "and reaches them after a choice");
	}

	void rulesDialog()
	{
		Flow flow;
		flow.openReport(match(14));
		flow.activate(on(ROW, 12));
		flow.scrollTo(3);
		flow.activate(on(RULES_LINK));
		check(flow.view == RULES && at(flow, BACK), "rules open over a report, on Back");
		flow.key(KEY_NEXT);
		check(at(flow, BACK), "their only control");
		flow.key(KEY_ENTER);
		check(flow.view == REPORT && flow.choice == 12 && flow.scroll == 3 && flow.snapshot.time == "2026-12-31 13:59:39 UTC" && at(flow, RULES_LINK),
			  "the report comes back as it was");
	}
}

int main(int argc, char** argv)
{
	lang::Catalog english;
	if (argc != 2 || !lang::readPo(argv[1], english, nullptr, true))
	{
		std::printf("FAIL: cannot read en.pot\n");
		return 1;
	}
	lang::use(english);
	email();
	choosing();
	moving();
	rulesDialog();
	if (!failures)
		std::printf("ok: player_report\n");
	return failures ? 1 : 0;
}
