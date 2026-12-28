// The label fit rule (ROBO-319, owner 2026-12-10) without GL, so tests/test_ui_fit.cpp can check it: a label wider
// than its box shrinks down to MIN_SIZE of its size, then is cut with "..."; a hovered cut label's full text is the
// tooltip unless the control has its own. UiKit.cpp fitText and CMenuManager::renderTooltip draw with it.
#pragma once
#include <algorithm>
#include <functional>
#include <string>

namespace ui
{
	namespace fit
	{
		const float MIN_SIZE = .8f;

		struct Result
		{
			std::string text; // what to draw
			float size; // at this size
			bool cut; // text is shorter than the label
		};

		// width(text, size) measures in the box's units
		inline Result fit(const std::string& label, float box, float size, const std::function<float(const std::string&, float)>& width)
		{
			const float full = width(label, size);
			if (full <= box || box <= 0)
				return {label, size, false};
			const float fitted = std::max(size * MIN_SIZE, size * box / full);
			// the first test: fitted fills the box exactly, and rounding can measure it a hair wider (ROBO-428)
			if (full * MIN_SIZE <= box || width(label, fitted) <= box)
				return {label, fitted, false};
			std::string cut = label;
			while (!cut.empty() && width(cut + "...", fitted) > box)
				cut.pop_back();
			return {cut + "...", fitted, true};
		}

		inline std::string tooltip(const std::string& own, const std::string& cutLabel)
		{
			return own.empty() ? cutLabel : own;
		}
	}
}
