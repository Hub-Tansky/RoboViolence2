#include "ReportScreen.h"
#include "Autotest.h"
#include "Console.h"
#include "FontCodes.h"
#include "GameVar.h"
#include "Lang.h"
#include "UiGrid.h"
#include "Zeven.h"

#include <algorithm>
#include <cmath>
#include <utility>

extern roboviolence2::Autotest* autotest; // main.cpp: the running --autotest, or null

namespace k = ui::kit;
using namespace report;

namespace
{
	// 1080p pixels, from the approved design
	const float REPORT_W = 1110, RULES_W = 925, PAD_X = 38, PAD_Y = 32, HEADER = 90;
	const float LEFT_W = 398, COLUMN_GAP = 42, SECTION = 62, ROW_H = 40, TRACK_W = 18, OTHER_H = 56, OTHER_GAP = 16;
	const float DETAIL_PITCH = 47.5f, LABEL_W = 158, HINT = 23, STATUS = 22, FOOTER_H = 56, FOOTER_GAP = 16, BUTTON_MIN = 128;
	const float SCOPE = 25, RULE = 26, HOW = 23, NUMBER_W = 56;
	const float LINE = 1.27f; // line height in em
	const float SMALLEST = 21; // 14 pixels at 720p
	const float WHEEL_ROWS = 2; // per notch
	const k::Colour ROW_HOT = {0x30 / 255.f, 0x37 / 255.f, 0x38 / 255.f};

	const char* const HINTS[] = {"lang_report_hintNobody", "lang_report_hintEmpty", "lang_report_hintPlayer", "lang_report_hintOther"};
	const char* const STATUSES[] = {"lang_report_noMailApp", "lang_report_addressCopied", "lang_report_detailsCopied",
									"lang_report_copyFailed", "lang_report_mailRequested", "lang_report_mailFailed"};
	const char* const RULE_KEYS[] = {"lang_rules_respect", "lang_rules_content", "lang_rules_privacy", "lang_rules_spam", "lang_rules_fairPlay"};

	// The kit in 1080p pixels
	float width(const std::string& s, float size, k::Face face = k::BODY)
	{
		return k::textWidth(s.c_str(), size * k::R, face) / k::R;
	}

	// Text on the middle of a line of height h
	float text(const std::string& s, float x, float top, float h, float size, k::Face face = k::BODY, const k::Colour& c = k::INK, k::Align align = k::LEFT)
	{
		const float middle = face == k::BODY || face == k::BODY_STRONG ? .43f : .53f; // above the kit's text top, in em
		return k::text(s.c_str(), x * k::R, (top + h / 2 - middle * size) * k::R, size * k::R, face, c, align) / k::R;
	}

	void icon(const char* name, float x, float y, float size, const k::Colour& c)
	{
		k::glyph(name, x * k::R, y * k::R, size * k::R, c);
	}

	void line(float x, float y, float w)
	{
		k::line(x * k::R, y * k::R, (x + w) * k::R);
	}

	// size, or as small as SMALLEST to fit w
	float fitted(const std::string& s, float w, float size, k::Face face)
	{
		const float full = width(s, size, face);
		return full <= w ? size : std::max(SMALLEST, size * w / full);
	}

	std::string ellipsis(const std::string& s, float w, float size, k::Face face)
	{
		const auto measure = [&](const std::string& part)
		{ return width(part, size, face); };
		return measure(s) <= w ? s : ui::fit::shortened(s, w, measure);
	}

	std::vector<ui::fit::Line> wrap(const std::string& s, float w, float size)
	{
		return ui::fit::wrap(s, w, [size](const std::string& part, bool bold)
							 { return width(part, size, bold ? k::BODY_STRONG : k::BODY); });
	}

	float height(const std::vector<ui::fit::Line>& lines, float size)
	{
		return (float)lines.size() * size * LINE;
	}

	void paragraph(const std::vector<ui::fit::Line>& lines, float x, float top, float size, const k::Colour& c = k::INK)
	{
		for (const ui::fit::Line& runs : lines)
		{
			float at = x;
			for (const ui::fit::Run& run : runs)
				at += text(run.text, at, top, size * LINE, size, run.bold ? k::BODY_STRONG : k::BODY, c);
			top += size * LINE;
		}
	}

	// The tallest of the texts one place shows, so the dialog keeps its size when the text changes
	template <size_t N>
	float tallest(const char* const (&keys)[N], float w, float size)
	{
		float most = 2 * size * LINE;
		for (const char* key : keys)
			most = std::max(most, height(wrap(lang::tr(key), w, size), size));
		return most;
	}

	std::string upper(const char* s)
	{
		std::string out(s);
		out.push_back('\0');
		bv2::upperFontText(&out[0]);
		out.pop_back();
		return out;
	}

	const char* iconOf(Control control)
	{
		switch (control)
		{
			case COPY_DETAILS:
				return "report-copy";
			case OPEN_EMAIL:
				return "report-email";
			case NEW_REPORT:
				return "report-player";
			default:
				return nullptr;
		}
	}

	Focus on(Control control, int row = 0)
	{
		Focus focus;
		focus.control = control;
		focus.row = row;
		return focus;
	}
}

const char* ReportScreen::label(Control control) const
{
	switch (control)
	{
		case RULES_LINK:
			return lang::tr("lang_match_playerRules");
		case OTHER_ROW:
			return lang::tr("lang_report_other");
		case COPY_ADDRESS:
			return lang::tr("lang_report_copyAddress");
		case BACK:
			return lang::tr(flow.view == RULES && flow.rulesOverReport ? "lang_rules_backToReport" : "lang_report_back");
		case COPY_DETAILS:
			return lang::tr("lang_report_copyDetails");
		case OPEN_EMAIL:
			return lang::tr("lang_report_openEmail");
		case NEW_REPORT:
			return lang::tr("lang_match_reportPlayer");
		default:
			return "";
	}
}

void ReportScreen::openReport()
{
	flow.openReport(takeSnapshot());
	status = STATUSES[0];
	pressing = dragging = false;
	layout();
}

void ReportScreen::openRules()
{
	flow.openRules();
	pressing = dragging = false;
	layout();
}

void ReportScreen::act(Action action)
{
	const std::string body = bodyText(flow.snapshot, flow.choice);
	const auto send = [this](const char* what, const std::string& value, bool (*desktop)(const std::string&))
	{
		if (!autotest)
			return !failDesktop && desktop(value);
		console->add(CString("> report %s %s", what, value.c_str()));
		return !failDesktop;
	};
	switch (action)
	{
		case DO_COPY_ADDRESS:
			status = STATUSES[send("copy", ADDRESS, dkwSetClipboardText) ? 1 : 3];
			break;
		case DO_COPY_DETAILS:
			status = STATUSES[send("copy", body, dkwSetClipboardText) ? 2 : 3];
			break;
		case DO_OPEN_EMAIL:
			status = STATUSES[send("open", mailLink(body), dkwOpenUrl) ? 4 : 5];
			break;
		case DO_NEW_REPORT:
			openReport();
			break;
		case NOTHING:
			break;
	}
}

void ReportScreen::press(Key key)
{
	focusShown = true;
	const int before = flow.choice;
	const Action action = flow.key(key);
	if (key == KEY_ENTER && playSound)
		playSound(true);
	if (flow.choice != before)
		status = STATUSES[0];
	act(action);
}

void ReportScreen::layoutFooter(const std::vector<Control>& controls, float bottom)
{
	// right to left; long translations shrink together when the row is too narrow
	std::vector<float> widths;
	float total = FOOTER_GAP * (float)(controls.size() - 1);
	for (const Control control : controls)
	{
		const float w = width(upper(label(control)), 32, k::HEADING) + 52 + (iconOf(control) ? 39.f : 0.f);
		widths.push_back(std::max(BUTTON_MIN, w));
		total += widths.back();
	}
	const float room = box.w - 2 * PAD_X;
	footerScale = std::min(1.f, room / total);
	float x = box.x + box.w - PAD_X - std::min(room, total);
	for (size_t i = 0; i < controls.size(); ++i)
	{
		items.push_back({on(controls[i]), {x, bottom - FOOTER_H, widths[i] * footerScale, FOOTER_H}});
		x += (widths[i] + FOOTER_GAP) * footerScale;
	}
}

void ReportScreen::layoutReport()
{
	const float inner = REPORT_W - 2 * PAD_X, rightW = inner - LEFT_W - COLUMN_GAP;
	const int count = (int)flow.snapshot.players.size();
	empty = wrap(lang::tr("lang_report_nobodyHere"), LEFT_W - 40, SCOPE);
	const float listH = count ? (float)std::min(count, VISIBLE_ROWS) * ROW_H : height(empty, SCOPE) + 40;
	const float hintH = tallest(HINTS, rightW, HINT), statusH = tallest(STATUSES, rightW, STATUS);
	const float detailsH = 24 + 5 * DETAIL_PITCH + 6;
	const float columns = std::max(SECTION + listH + OTHER_GAP + OTHER_H, SECTION + 56 + detailsH + 16 + hintH + 20 + statusH);
	const float h = PAD_Y + HEADER + columns + 24 + FOOTER_H + PAD_Y;
	box = {(ui::gridWidth() / k::R - REPORT_W) / 2, (1080 - h) / 2, REPORT_W, h};

	const float left = box.x + PAD_X, right = left + LEFT_W + COLUMN_GAP, top = box.y + PAD_Y + HEADER;
	const float link = width(label(RULES_LINK), 24, k::BODY_STRONG) + 27 + 12 + 8;
	items.push_back({on(RULES_LINK), {box.x + box.w - PAD_X - link, box.y + PAD_Y + 13, link, 48}});

	list = {left, top + SECTION, LEFT_W, listH};
	track = {};
	if (count > VISIBLE_ROWS)
	{
		track = {left + LEFT_W - TRACK_W, list.y, TRACK_W, listH};
		list.w -= TRACK_W;
	}
	for (int i = 0; i < count; ++i)
	{
		const float y = list.y + ((float)i - flow.scroll) * ROW_H, from = std::max(y, list.y), to = std::min(y + ROW_H, list.y + listH);
		if (to > from)
			items.push_back({on(ROW, i), {left, from, list.w, to - from}});
	}
	items.push_back({on(OTHER_ROW), {left, list.y + listH + OTHER_GAP, LEFT_W, OTHER_H}});

	address = {right, top + SECTION, rightW, 56};
	// the address gives way to its button's label first, then the label to the address
	const float copyFull = width(label(COPY_ADDRESS), 22, k::BODY_STRONG) + 31;
	addressSize = fitted(ADDRESS, rightW - 18 - 14 - 14 - copyFull, 26, k::BODY_STRONG);
	const float copyW = std::min(copyFull, rightW - 18 - 14 - 14 - width(ADDRESS, addressSize, k::BODY_STRONG));
	items.push_back({on(COPY_ADDRESS), {address.x + address.w - 14 - copyW, address.y + 4, copyW, 48}});
	detailsTop = address.y + address.h + 24;
	labelColumn = LABEL_W;
	for (const char* key : {"lang_report_reporting", "lang_report_yourName", "lang_report_server", "lang_report_map", "lang_report_time"})
		labelColumn = std::max(labelColumn, width(lang::tr(key), 25) + 16);
	hintTop = address.y + address.h + detailsH + 16;
	statusTop = hintTop + hintH + 20;
	layoutFooter({BACK, COPY_DETAILS, OPEN_EMAIL}, box.y + h - PAD_Y);
}

void ReportScreen::layoutRules()
{
	const float inner = RULES_W - 2 * PAD_X;
	const auto strong = [](const char* key)
	{ return std::string(1, ui::fit::BOLD_ON) + lang::tr(key) + ui::fit::BOLD_OFF; };
	scope = wrap(lang::tr("lang_rules_scope"), inner, SCOPE);
	how = wrap(lang::format(lang::tr("lang_rules_howToReport"), {{"report", strong("lang_match_reportPlayer")}, {"other", strong("lang_report_other")}}), inner, HOW);
	float h = PAD_Y + HEADER + height(scope, SCOPE) + 24;
	for (size_t i = 0; i < 5; ++i)
	{
		rules[i] = wrap(lang::tr(RULE_KEYS[i]), inner - NUMBER_W, RULE);
		h += height(rules[i], RULE) + 34;
	}
	h += 20 + height(how, HOW) + 28 + FOOTER_H + PAD_Y;
	box = {(ui::gridWidth() / k::R - RULES_W) / 2, (1080 - h) / 2, RULES_W, h};
	if (flow.rulesOverReport)
		layoutFooter({BACK}, box.y + h - PAD_Y);
	else
		layoutFooter({BACK, NEW_REPORT}, box.y + h - PAD_Y);
}

void ReportScreen::layout()
{
	items.clear();
	if (flow.view == REPORT)
		layoutReport();
	else if (flow.view == RULES)
		layoutRules();
}

const ReportScreen::Item* ReportScreen::itemAt(float x, float y) const
{
	for (const Item& item : items)
		if (item.rect.has(x, y) && flow.enabled(item.focus.control))
			return &item;
	return nullptr;
}

ReportScreen::Rect ReportScreen::rectOf(Control control) const
{
	for (const Item& item : items)
		if (item.focus.control == control)
			return item.rect;
	return {};
}

void ReportScreen::update(int menuKey)
{
	const auto down = [](int key)
	{ return dkiGetState(key) == DKI_DOWN; };
	const auto held = [](int key)
	{ return dkiGetState(key) == DKI_DOWN || dkiGetState(key) == DKI_HOLD; }; // not the tick that lets go (DKI_UP)
	const std::pair<int, Key> keys[] = {{DIK_UP, KEY_UP}, {DIK_DOWN, KEY_DOWN}, {DIK_HOME, KEY_HOME}, {DIK_END, KEY_END}, {DIK_RETURN, KEY_ENTER}, {DIK_NUMPADENTER, KEY_ENTER}};
	if (down(DIK_TAB))
	{
		press(held(DIK_LSHIFT) || held(DIK_RSHIFT) ? KEY_PREVIOUS : KEY_NEXT);
		return;
	}
	for (const auto& entry : keys)
		if (down(entry.first))
		{
			press(entry.second);
			return;
		}
	if (down(DIK_ESCAPE) || down(menuKey))
	{
		focusShown = true;
		flow.back();
		return;
	}

	layout();
	const float x = (float)ui::cursorX() / k::R, y = (float)ui::cursorY() / k::R;
	const int button = gameVar.cl_enableXBox360Controller ? DKI_JOY_BUTTON1 : DKI_MOUSE_BUTTON1; // as CControl clicks
	const int state = dkiGetState(button);
	const float rows = (float)flow.snapshot.players.size();
	const bool overList = flow.view == REPORT && (list.has(x, y) || track.has(x, y));
	if (overList && dkiGetMouseWheelVel())
	{
		flow.scrollTo(flow.scroll - (float)dkiGetMouseWheelVel() / 120 * WHEEL_ROWS);
		layout();
	}

	const Item* under = dragging ? nullptr : itemAt(x, y);
	if (under && (!hovering || !(hover == under->focus)) && playSound)
		playSound(false);
	hovering = under != nullptr;
	if (under)
		hover = under->focus;

	if (state == DKI_DOWN)
	{
		focusShown = false;
		pressing = hovering;
		pressed = hover;
		if (flow.view == REPORT && track.has(x, y))
		{
			// on the thumb the drag keeps its hold; elsewhere the thumb jumps under the pointer
			const float thumb = track.h * VISIBLE_ROWS / rows, at = track.y + track.h * flow.scroll / rows;
			grip = y >= at && y < at + thumb ? y - at : thumb / 2;
			dragging = true;
		}
	}
	if (dragging)
	{
		flow.scrollTo((y - track.y - grip) / track.h * rows);
		layout();
	}
	if (state == DKI_UP || state == DKI_NOTHING)
	{
		dragging = false;
		if (pressing && state == DKI_UP && hovering && hover == pressed)
		{
			if (playSound)
				playSound(true);
			const int before = flow.choice;
			const Action action = flow.activate(pressed);
			if (flow.choice != before)
				status = STATUSES[0];
			act(action);
		}
		pressing = false;
	}
}

bool ReportScreen::hovered(const Focus& focus) const
{
	return hovering && hover == focus && flow.enabled(focus.control);
}

void ReportScreen::renderFocus(const Focus& focus, const Rect& r, float offset)
{
	if (!focusShown || !(flow.focus == focus))
		return;
	const float x = (r.x - offset) * k::R, y = (r.y - offset) * k::R, w = (r.w + 2 * offset) * k::R, h = (r.h + 2 * offset) * k::R;
	const float edge = std::max(2 * k::R, k::hair());
	k::flat(x, y, w, edge, k::AMBER);
	k::flat(x, y + h - edge, w, edge, k::AMBER);
	k::flat(x, y, edge, h, k::AMBER);
	k::flat(x + w - edge, y, edge, h, k::AMBER);
}

void ReportScreen::renderHeader(const char* mark, const char* title, float right)
{
	const float x = box.x + PAD_X, top = box.y + PAD_Y;
	icon(mark, x, top + 17, 39, k::INK);
	const std::string shown = upper(title);
	text(shown, x + 55, top, 75, fitted(shown, right - x - 55, 49, k::HEADING), k::HEADING);
}

void ReportScreen::renderLink(Control control, const char* mark, float iconSize, const char* caption, float size)
{
	const Rect r = rectOf(control);
	const k::Colour& c = hovered(on(control)) ? k::AMBER : k::INK;
	const float gap = iconSize > 24 ? 12.f : 8.f, x = r.x + (iconSize > 24 ? 4.f : 0.f), room = r.x + r.w - x - iconSize - gap;
	icon(mark, x, r.y + (r.h - iconSize) / 2, iconSize, c);
	const float used = fitted(caption, room + 1, size, k::BODY_STRONG);
	text(ellipsis(caption, room + 1, used, k::BODY_STRONG), x + iconSize + gap, r.y, r.h, used, k::BODY_STRONG, c);
	renderFocus(on(control), r, 3);
}

void ReportScreen::renderFooter()
{
	for (const Item& item : items)
	{
		const Control control = item.focus.control;
		if (control != BACK && control != COPY_DETAILS && control != OPEN_EMAIL && control != NEW_REPORT)
			continue;
		const Rect& r = item.rect;
		const bool usable = flow.enabled(control), hot = hovered(item.focus);
		const bool primary = usable && (control == OPEN_EMAIL || control == NEW_REPORT);
		const k::Colour ink = !usable ? k::DIM : primary ? k::OIL
											 : hot		 ? k::AMBER
														 : k::INK;
		k::plate(r.x * k::R, r.y * k::R, r.w * k::R, r.h * k::R, primary ? k::AMBER : usable ? k::RAISED
																							 : k::PANEL,
				 primary || hot ? &k::AMBER : &k::STEEL);
		if (primary && hot)
			k::flat(r.x * k::R, r.y * k::R, r.w * k::R, r.h * k::R, k::INK, .2f);
		const std::string caption = upper(label(control));
		const float size = 32 * footerScale, captionW = width(caption, size, k::HEADING), mark = iconOf(control) ? 27.f : 0.f, gap = mark > 0 ? 12.f * footerScale : 0;
		const float x = r.x + (r.w - captionW - mark - gap) / 2;
		if (mark > 0)
			icon(iconOf(control), x, r.y + (r.h - mark) / 2, mark, ink);
		text(caption, x + mark + gap, r.y, r.h, size, k::HEADING, ink);
		renderFocus(item.focus, r, 3);
	}
}

void ReportScreen::renderRow(const Rect& r, const std::string& caption, const Focus& focus, bool chosen, bool boxed)
{
	k::flat(r.x * k::R, r.y * k::R, r.w * k::R, r.h * k::R, chosen || hovered(focus) ? ROW_HOT : k::PANEL);
	if (boxed)
		k::border(r.x * k::R, r.y * k::R, r.w * k::R, r.h * k::R, k::STEEL);
	if (chosen)
		k::flat(r.x * k::R, r.y * k::R, 4 * k::R, r.h * k::R, k::AMBER);
	const k::Face face = chosen ? k::BODY_STRONG : k::BODY;
	const float size = boxed ? 23.f : 24.f, room = r.w - 36;
	const k::Colour& ink = chosen ? k::AMBER : k::INK;
	if (boxed && width(caption, size, k::BODY_STRONG) > room)
	{
		// a long translation takes two lines
		const std::vector<ui::fit::Line> lines = wrap(caption, room, SMALLEST);
		const float lineH = SMALLEST * 1.15f;
		float top = r.y + (r.h - (float)lines.size() * lineH) / 2;
		for (const ui::fit::Line& runs : lines)
		{
			text(runs.empty() ? "" : runs[0].text, r.x + 18, top, lineH, SMALLEST, face, ink);
			top += lineH;
		}
	}
	else
		text(ellipsis(caption, room, size, face), r.x + 18, r.y, r.h, size, face, ink);
	if (boxed)
		renderFocus(focus, r, 0);
}

void ReportScreen::renderReport()
{
	const Snapshot& s = flow.snapshot;
	const float left = box.x + PAD_X, sections = box.y + PAD_Y + HEADER, count = (float)s.players.size();
	renderHeader("report-player", lang::tr("lang_match_reportPlayer"), rectOf(RULES_LINK).x - 16);
	renderLink(RULES_LINK, "player-rules", 27, label(RULES_LINK), 24);

	const std::string choose = lang::tr("lang_report_choosePlayer"), emailTo = lang::tr("lang_report_emailTo");
	text(choose, left, sections, 60, fitted(choose, LEFT_W, 34, k::HEADING), k::HEADING);
	text(emailTo, address.x, sections, 60, fitted(emailTo, address.w, 34, k::HEADING), k::HEADING);

	k::flat(left * k::R, list.y * k::R, LEFT_W * k::R, list.h * k::R, k::PANEL);
	if (s.players.empty())
		paragraph(empty, left + 20, list.y + 20, SCOPE, k::DIM);
	// rows half under an edge are cut by the scissor
	glPushAttrib(GL_SCISSOR_BIT | GL_ENABLE_BIT);
	glEnable(GL_SCISSOR_TEST);
	ui::scissor(list.x * k::R, list.y * k::R, list.w * k::R, list.h * k::R);
	const int first = (int)flow.scroll, last = std::min((int)s.players.size(), (int)std::ceil(flow.scroll + VISIBLE_ROWS));
	const auto row = [&](int i)
	{ return Rect{list.x, list.y + ((float)i - flow.scroll) * ROW_H, list.w, ROW_H}; };
	for (int i = first; i < last; ++i)
		renderRow(row(i), s.players[(size_t)i], on(ROW, i), flow.choice == i, false);
	// over every fill, or the next row's hides the line between two pixels
	for (int i = first; i < last; ++i)
		line(list.x, row(i).y + ROW_H - 1, list.w);
	if (flow.focus.control == ROW)
		renderFocus(flow.focus, row(flow.focus.row), 0);
	glPopAttrib();
	if (track.w > 0)
	{
		const bool hot = track.has((float)ui::cursorX() / k::R, (float)ui::cursorY() / k::R);
		k::flat((track.x + 5) * k::R, (track.y + track.h * flow.scroll / count + 3) * k::R, 8 * k::R, (track.h * VISIBLE_ROWS / count - 6) * k::R,
				dragging ? k::AMBER : hot ? k::INK
										  : k::DIM);
	}
	renderRow(rectOf(OTHER_ROW), label(OTHER_ROW), on(OTHER_ROW), flow.choice == OTHER, true);

	k::flat(address.x * k::R, address.y * k::R, address.w * k::R, address.h * k::R, k::PANEL);
	text(ADDRESS, address.x + 18, address.y, address.h, addressSize, k::BODY_STRONG);
	renderLink(COPY_ADDRESS, "report-copy", 22, label(COPY_ADDRESS), 22);

	const std::string target = flow.choice == NOBODY ? lang::tr("lang_report_nobodySelected") : flow.choice == OTHER ? label(OTHER_ROW)
																													 : s.players[(size_t)flow.choice];
	const std::pair<const char*, std::string> details[] = {{"lang_report_reporting", target}, {"lang_report_yourName", s.reporter}, {"lang_report_server", s.server}, {"lang_report_map", s.map}, {"lang_report_time", s.time}};
	float y = detailsTop;
	for (const auto& detail : details)
	{
		text(lang::tr(detail.first), address.x, y, 32, 25, k::BODY, k::DIM);
		const bool dim = &detail == details && flow.choice == NOBODY;
		text(ellipsis(detail.second, address.w - labelColumn, 25, k::BODY_STRONG), address.x + labelColumn, y, 32, 25, k::BODY_STRONG, dim ? k::DIM : k::INK);
		y += DETAIL_PITCH;
	}
	line(address.x, hintTop - 16, address.w);
	const char* hint = HINTS[flow.choice == OTHER ? 3 : flow.choice != NOBODY ? 2
													: s.players.empty()		  ? 1
																			  : 0];
	paragraph(wrap(lang::tr(hint), address.w, HINT), address.x, hintTop, HINT);
	paragraph(wrap(lang::tr(status), address.w, STATUS), address.x, statusTop, STATUS, k::DIM);
}

void ReportScreen::renderRules()
{
	const float left = box.x + PAD_X, inner = box.w - 2 * PAD_X;
	renderHeader("player-rules", lang::tr("lang_match_playerRules"), left + inner);
	float y = box.y + PAD_Y + HEADER;
	paragraph(scope, left, y, SCOPE);
	y += height(scope, SCOPE) + 24;
	for (size_t i = 0; i < 5; ++i)
	{
		line(left, y, inner);
		text("0" + std::to_string(i + 1), left, y + 17, RULE * LINE, 30, k::HEADING, k::DIM);
		paragraph(rules[i], left + NUMBER_W, y + 17, RULE);
		y += height(rules[i], RULE) + 34;
	}
	line(left, y, inner);
	paragraph(how, left, y + 20, HOW);
}

void ReportScreen::render()
{
	if (!isOpen())
		return;
	layout();
	ui::pushOrtho(ui::ANCHOR_LEFT);
	glPushAttrib(GL_ENABLE_BIT);
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	k::flat(0, 0, ui::gridWidth(), ui::GRID_H, k::PANEL, .77f);
	k::plate(box.x * k::R, box.y * k::R, box.w * k::R, box.h * k::R, k::RAISED);
	if (flow.view == REPORT)
		renderReport();
	else
		renderRules();
	renderFooter();
	glPopAttrib();
	ui::popOrtho();
}
