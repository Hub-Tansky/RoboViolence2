// The label fit rule (ROBO-319, owner 2026-12-10) without GL, so tests/test_ui_fit.cpp can check it: a label wider
// than its box shrinks down to MIN_SIZE of its size, then is cut with "..."; a hovered cut label's full text is the
// tooltip unless the control has its own. UiKit.cpp fitText and CMenuManager::renderTooltip draw with it.
#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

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

		// text cut to fit box, with "..." after it
		inline std::string shortened(std::string text, float box, const std::function<float(const std::string&)>& width)
		{
			while (!text.empty() && width(text + "...") > box)
				text.pop_back();
			return text + "...";
		}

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
			return {shortened(label, box, [&](const std::string& s)
							  { return width(s, fitted); }),
					fitted, true};
		}

		// Wrapped text (ROBO-150): lines of runs, each plain or strong. BOLD_ON and BOLD_OFF in the text switch between them
		const char BOLD_ON = '\x0E', BOLD_OFF = '\x0F';
		struct Run
		{
			std::string text;
			bool bold;
		};
		typedef std::vector<Run> Line;

		// text broken at spaces into lines of at most width; a longer word gets its own line. measure(text, bold)
		inline std::vector<Line> wrap(const std::string& text, float width, const std::function<float(const std::string&, bool)>& measure)
		{
			std::vector<Line> lines(1);
			float used = 0;
			bool bold = false;
			Line word; // may change weight inside, as in "bold," with a plain comma
			const auto add = [](Line& line, const std::string& s, bool strong)
			{
				if (line.empty() || line.back().bold != strong)
					line.push_back({"", strong});
				line.back().text += s;
			};
			const auto endWord = [&]
			{
				float length = 0;
				for (const Run& run : word)
					length += measure(run.text, run.bold);
				if (word.empty())
					return;
				if (!lines.back().empty())
				{
					const bool strong = lines.back().back().bold && word.front().bold;
					const float space = measure(" ", strong);
					if (used + space + length > width)
						lines.emplace_back(), used = 0;
					else
						add(lines.back(), " ", strong), used += space;
				}
				for (const Run& run : word)
					add(lines.back(), run.text, run.bold);
				used += length;
				word.clear();
			};
			for (const char c : text)
			{
				if (c == ' ')
					endWord();
				else if (c == BOLD_ON || c == BOLD_OFF)
					bold = c == BOLD_ON;
				else
					add(word, std::string(1, c), bold);
			}
			endWord();
			return lines;
		}

		inline std::string tooltip(const std::string& own, const std::string& cutLabel)
		{
			return own.empty() ? cutLabel : own;
		}
	}
}
