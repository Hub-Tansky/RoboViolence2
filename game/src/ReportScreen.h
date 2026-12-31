// The report and player rules dialogs over the open match menu (ROBO-150, ADR ROBO-150): layout, mouse, keys and drawing for
// report::Flow. Sizes are the approved 1080p pixels (rv2-docs style guide, section 12). While one is open the menu under it
// gets no input.
#pragma once

#include "PlayerReport.h"
#include "UiFit.h"
#include "UiKit.h"

#include <functional>
#include <string>
#include <vector>

class ReportScreen
{
public:
	report::Flow flow;
	std::function<report::Snapshot()> takeSnapshot; // the match as it is now
	std::function<void(bool click)> playSound; // click, or pointer over a control
	// The system's clipboard and URL opener; an autotest never reaches them (it prints instead)
	bool failDesktop = false; // the next ones report failure (console reportui, tests)
	const char* status = "lang_report_noMailApp"; // key of the line above the footer

	bool isOpen() const { return flow.view != report::CLOSED; }
	// Whether the last dialog closed by keyboard, so the menu shows focus on the control that opened it
	bool focusShown = false;

	void openReport();
	void openRules();
	void update(int menuKey); // once per step while open, with the key that toggles the match menu
	void render();

	void act(report::Action action);
	void press(report::Key key);

private:
	struct Rect
	{
		float x = 0, y = 0, w = 0, h = 0;
		bool has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
	};
	struct Item
	{
		report::Focus focus;
		Rect rect;
	};

	void layout();
	void layoutReport();
	void layoutRules();
	void layoutFooter(const std::vector<report::Control>& controls, float bottom);
	const Item* itemAt(float x, float y) const;
	Rect rectOf(report::Control control) const;

	void renderReport();
	void renderRules();
	void renderHeader(const char* icon, const char* title, float right);
	void renderRow(const Rect& rect, const std::string& label, const report::Focus& focus, bool chosen, bool boxed);
	void renderLink(report::Control control, const char* icon, float iconSize, const char* label, float size);
	void renderFooter();
	void renderFocus(const report::Focus& focus, const Rect& rect, float offset);
	bool hovered(const report::Focus& focus) const;
	const char* label(report::Control control) const;

	std::vector<Item> items; // clickable controls of this frame, rows clipped to the list
	Rect box, list, track, address;
	float detailsTop = 0, hintTop = 0, statusTop = 0, labelColumn = 0, footerScale = 1, addressSize = 26;
	std::vector<ui::fit::Line> scope, rules[5], how, empty;

	report::Focus hover, pressed;
	bool hovering = false, pressing = false, dragging = false;
	float grip = 0; // where on the thumb the drag holds it
};
