#include "PlayerReport.h"
#include "FontCodes.h"
#include "Lang.h"

#include <algorithm>

namespace report
{
	std::string clean(const std::string& name)
	{
		std::string out;
		for (const char c : name)
		{
			const unsigned char b = (unsigned char)c;
			if (c == '\n' || c == '\r')
				out += ' ';
			else if (b >= 32 && b != 127 && c != '{' && c != '}') // the old font draws braces as team marks
				out += c;
		}
		const size_t first = out.find_first_not_of(' ');
		return first == std::string::npos ? "?" : out.substr(first, out.find_last_not_of(' ') - first + 1);
	}

	std::string utcTime(std::time_t when)
	{
		char stamp[32] = "";
		if (const std::tm* utc = std::gmtime(&when))
			std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S UTC", utc);
		return stamp;
	}

	std::string bodyText(const Snapshot& snapshot, int choice)
	{
		if (choice == NOBODY)
			return "";
		lang::Args args = {{"reporter", snapshot.reporter}, {"server", snapshot.server}, {"map", snapshot.map}, {"time", snapshot.time}};
		if (choice != OTHER)
			args.push_back({"player", snapshot.players.at((size_t)choice)});
		return bv2::fontTextToUtf8(lang::format(lang::tr(choice == OTHER ? "lang_report_bodyOther" : "lang_report_bodyPlayer"), args));
	}

	namespace
	{
		std::string percentEncoded(const std::string& utf8)
		{
			static const char HEX[] = "0123456789ABCDEF";
			std::string out;
			for (const char c : utf8)
			{
				const unsigned char b = (unsigned char)c;
				if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~')
					out += c;
				else if (c == '\n')
					out += "%0D%0A";
				else
				{
					out += '%';
					out += HEX[b / 16];
					out += HEX[b % 16];
				}
			}
			return out;
		}
	}

	std::string mailLink(const std::string& body)
	{
		// "+" as %2B: some mail apps read a bare one as a space
		const std::string address = ADDRESS;
		const size_t at = address.find('@');
		return "mailto:" + percentEncoded(address.substr(0, at)) + address.substr(at) + "?subject=" + percentEncoded(SUBJECT) + "&body=" + percentEncoded(body);
	}

	void Flow::show(View next, Control focused)
	{
		view = next;
		focus = Focus();
		focus.control = focused;
	}

	void Flow::openReport(const Snapshot& taken)
	{
		snapshot = taken;
		choice = NOBODY;
		scroll = 0;
		rulesOverReport = false;
		show(REPORT, HEADING);
	}

	void Flow::openRules()
	{
		rulesOverReport = false;
		show(RULES, BACK);
	}

	void Flow::back()
	{
		if (view == RULES && rulesOverReport)
		{
			rulesOverReport = false;
			show(REPORT, RULES_LINK);
		}
		else
			close();
	}

	void Flow::close()
	{
		*this = Flow();
	}

	bool Flow::enabled(Control control) const
	{
		return (control != COPY_DETAILS && control != OPEN_EMAIL) || choice != NOBODY;
	}

	std::vector<Focus> Flow::order() const
	{
		std::vector<Focus> stops;
		const auto add = [&](Control control, int row = 0)
		{
			Focus stop;
			stop.control = control;
			stop.row = row;
			if (enabled(control))
				stops.push_back(stop);
		};
		if (view == RULES)
		{
			add(BACK);
			if (!rulesOverReport)
				add(NEW_REPORT);
			return stops;
		}
		add(RULES_LINK);
		for (int i = 0; i < (int)snapshot.players.size(); ++i)
			add(ROW, i);
		for (const Control control : {OTHER_ROW, COPY_ADDRESS, BACK, COPY_DETAILS, OPEN_EMAIL})
			add(control);
		return stops;
	}

	void Flow::scrollTo(float rows)
	{
		scroll = std::max(0.f, std::min(rows, (float)((int)snapshot.players.size() - VISIBLE_ROWS)));
		// Enter never picks a name out of view
		if (focus.control == ROW && ((float)focus.row + 1 <= scroll || (float)focus.row >= scroll + VISIBLE_ROWS))
			focus = Focus();
	}

	void Flow::focusRow(int row)
	{
		const int count = (int)snapshot.players.size();
		row = (row + count + 1) % (count + 1);
		focus.control = row == count ? OTHER_ROW : ROW;
		focus.row = row;
		if (focus.control == ROW)
			scrollTo(std::min((float)row, std::max(scroll, (float)(row - VISIBLE_ROWS + 1))));
	}

	Action Flow::activate(const Focus& what)
	{
		if (!enabled(what.control))
			return NOTHING;
		focus = what;
		switch (what.control)
		{
			case RULES_LINK:
				rulesOverReport = true;
				show(RULES, BACK);
				break;
			case ROW:
				choice = what.row;
				break;
			case OTHER_ROW:
				choice = OTHER;
				break;
			case BACK:
				back();
				break;
			case COPY_ADDRESS:
				return DO_COPY_ADDRESS;
			case COPY_DETAILS:
				return DO_COPY_DETAILS;
			case OPEN_EMAIL:
				return DO_OPEN_EMAIL;
			case NEW_REPORT:
				return DO_NEW_REPORT;
			case HEADING:
				break;
		}
		return NOTHING;
	}

	Action Flow::key(Key pressed)
	{
		if (view == CLOSED)
			return NOTHING;
		if (pressed == KEY_ENTER)
			return activate(focus);
		if (pressed == KEY_NEXT || pressed == KEY_PREVIOUS)
		{
			const std::vector<Focus> stops = order();
			const int count = (int)stops.size(), step = pressed == KEY_NEXT ? 1 : -1;
			const int at = (int)(std::find(stops.begin(), stops.end(), focus) - stops.begin()); // count: the heading
			const Focus next = at == count ? stops[step > 0 ? 0 : count - 1] : stops[(at + step + count) % count];
			if (next.control == ROW)
				focusRow(next.row);
			else
				focus = next;
			return NOTHING;
		}
		const int players = (int)snapshot.players.size();
		if (view != REPORT || (focus.control != HEADING && focus.control != ROW && focus.control != OTHER_ROW))
			return NOTHING;
		const int last = std::max(0, players - 1); // with nobody else here, OTHER_ROW
		if (pressed == KEY_HOME)
			focusRow(0);
		else if (pressed == KEY_END)
			focusRow(last);
		else if (focus.control == HEADING)
			focusRow(pressed == KEY_DOWN ? 0 : last);
		else
			focusRow((focus.control == ROW ? focus.row : players) + (pressed == KEY_DOWN ? 1 : -1));
		return NOTHING;
	}
}
