// The noir interface kit (ROBO-263, UiKit.h). Shapes follow round 7's mockups.js, sizes in 1080p pixels times R.
#include "UiKit.h"
#include "FontCodes.h"
#include "AssetRegistry.h"
#include "HudText.h"
#include "UiGrid.h"
#include "Zeven.h"

#include <algorithm>
#include <map>
#include <string>

namespace ui
{
	namespace kit
	{
		const Colour PANEL = {0x15 / 255.f, 0x19 / 255.f, 0x1B / 255.f};
		const Colour RAISED = {0x1E / 255.f, 0x24 / 255.f, 0x25 / 255.f};
		const Colour STEEL = {0x5A / 255.f, 0x57 / 255.f, 0x4E / 255.f};
		const Colour INK = {0xE1 / 255.f, 0xE1 / 255.f, 0xE1 / 255.f};
		const Colour DIM = {0x9A / 255.f, 0x9A / 255.f, 0x9A / 255.f};
		const Colour OUTLINE = {0x0A / 255.f, 0x0A / 255.f, 0x0A / 255.f};
		const Colour AMBER = {0xFF / 255.f, 0xA6 / 255.f, 0x37 / 255.f};
		const Colour BLUE = {0x2F / 255.f, 0x7B / 255.f, 0xFF / 255.f};
		const Colour RED = {0xE8 / 255.f, 0x34 / 255.f, 0x3A / 255.f};
		const Colour OIL = {0x0B / 255.f, 0x0B / 255.f, 0x0C / 255.f};

		namespace
		{
			unsigned int fonts[4] = {};
			std::map<std::string, unsigned int> textures;

			unsigned int loadFont(const char* id)
			{
				if (bv2::assetKnown(id))
				{
					const unsigned int f = dkfCreateFontNatural(bv2::assetPath(id));
					if (f)
						return f;
				}
				return dkfCreateFont(bv2::assetPath("fonts/babo"));
			}

			void colour(const Colour& c, float alpha = 1)
			{
				glColor4f(c.r, c.g, c.b, alpha);
			}

			// Binds face; returns the line height that gives an em of `size`, and the line top for a mock-up y
			float bindFace(Face face, float size, float y, float& top)
			{
				dkfBindFont(fonts[face]);
				float ascent = 0, em = 1;
				dkfGetFontMetrics(&ascent, &em);
				const float lineHeight = size / em;
				top = y + 0.83f * size - ascent * lineHeight;
				return lineHeight;
			}
		}

		void load()
		{
			fonts[TITLE] = loadFont("fonts/title-bold");
			fonts[HEADING] = loadFont("fonts/title");
			fonts[BODY] = loadFont("fonts/body");
			fonts[BODY_STRONG] = loadFont("fonts/body-strong");
		}

		void unload()
		{
			for (unsigned int& f : fonts)
				dkfDeleteFont(&f);
			for (auto& t : textures)
				dktDeleteTexture(&t.second);
			textures.clear();
		}

		float hair()
		{
			const view::Rect v = view::current();
			return v.h > 0 ? GRID_H / (float)v.h : 1;
		}

		void flat(float x, float y, float w, float h, const Colour& c, float alpha)
		{
			if (w <= 0 || h <= 0)
				return;
			glDisable(GL_TEXTURE_2D);
			colour(c, alpha);
			glBegin(GL_QUADS);
			glVertex2f(x, y);
			glVertex2f(x, y + h);
			glVertex2f(x + w, y + h);
			glVertex2f(x + w, y);
			glEnd();
		}

		void border(float x, float y, float w, float h, const Colour& c)
		{
			const float p = hair();
			flat(x, y, w, p, c);
			flat(x, y + h - p, w, p, c);
			flat(x, y, p, h, c);
			flat(x + w - p, y, p, h, c);
		}

		void plate(float x, float y, float w, float h, const Colour& fill, const Colour* edge, float alpha)
		{
			flat(x, y, w, h, fill, alpha);
			if (edge)
				border(x, y, w, h, *edge);
		}

		void line(float x1, float y, float x2, const Colour& c)
		{
			flat(x1, y, x2 - x1, hair(), c);
		}

		float bind(Face face, float size, float y, float& top)
		{
			return bindFace(face, size, y, top);
		}

		namespace
		{
			bool tracing = false;
			float traceBox = 0; // the box the next text() fills, grid units; 0 for none
			std::string traceLines;
		}

		void startTextTrace()
		{
			tracing = true;
			traceLines.clear();
		}

		std::string takeTextTrace()
		{
			tracing = false;
			std::string out;
			out.swap(traceLines);
			return out;
		}

		// text() in a box of width w (grid units), for the trace only
		static float boxedText(float w, const char* s, float x, float y, float size, Face face, const Colour& c, Align a)
		{
			traceBox = w;
			const float drawn = text(s, x, y, size, face, c, a);
			traceBox = 0;
			return drawn;
		}

		namespace
		{
			const char* traceSource = nullptr; // the full label while fitText draws a shorter one
			float traceWidth = 0; // its width and size before fitting
			float traceSize = 0;
			std::string cutHover; // the full text of a hovered label fitText cut, for the tooltip
			const float MIN_FIT = .8f; // a label shrinks to 80 % of its size at most (owner, ROBO-319)
		}

		// A label in a box of width w: as is when it fits, else smaller down to MIN_FIT of its size (kept vertically
		// centred), else at MIN_FIT and cut with "..."; a cut label under the mouse puts its full text in cutHover
		static float fitText(float w, const char* s, float x, float y, float size, Face face, const Colour& c, Align a, State state)
		{
			const float full = s ? textWidth(s, size, face) : 0;
			if (full <= w || w <= 0)
				return boxedText(w, s, x, y, size, face, c, a);
			const float fitted = std::max(size * MIN_FIT, size * w / full);
			y += (size - fitted) / 2;
			traceSource = s;
			traceWidth = full;
			traceSize = size;
			float drawn;
			if (textWidth(s, fitted, face) <= w)
				drawn = boxedText(w, s, x, y, fitted, face, c, a);
			else
			{
				std::string cut = s;
				while (!cut.empty() && textWidth((cut + "...").c_str(), fitted, face) > w)
					cut.pop_back();
				cut += "...";
				drawn = boxedText(w, cut.c_str(), x, y, fitted, face, c, a);
				if (state == HOVER)
					cutHover = s;
			}
			traceSource = nullptr;
			traceWidth = 0;
			return drawn;
		}

		std::string takeCutHover()
		{
			std::string out;
			out.swap(cutHover);
			return out;
		}

		float textWidth(const char* s, float size, Face face)
		{
			float top = 0;
			const float lineHeight = bindFace(face, size, 0, top);
			return dkfGetStringWidth(lineHeight, const_cast<char*>(s));
		}

		float text(const char* s, float x, float y, float size, Face face, const Colour& c, Align a, bool outline)
		{
			if (!s || !*s)
				return 0;
			float top = 0;
			const float lineHeight = bindFace(face, size, y, top);
			char* t = const_cast<char*>(s);
			const float w = dkfGetStringWidth(lineHeight, t);
			const float left = a == CENTRE ? x - w / 2 : a == RIGHT ? x - w
																	: x;
			glEnable(GL_TEXTURE_2D);
			if (outline)
			{
				// the mock-up's dark edge: six offset passes (1080p pixels)
				static const float passes[6][2] = {{-2, 1}, {2, 1}, {0, -1}, {0, 3}, {-1, 3}, {1, 3}};
				// without colour codes, so the edge stays dark under a coloured word (ROBO-310)
				std::string plain = colourless(s);
				colour(OUTLINE, .72f);
				for (const auto& p : passes)
					dkfPrint(lineHeight, left + p[0] * R, top + p[1] * R, 0, plain.data());
			}
			colour(c);
			dkfPrint(lineHeight, left, top, 0, t);
			if (tracing)
			{
				std::string line = traceSource ? traceSource : s;
				for (char& ch : line)
					if (ch == '\t' || ch == '\n')
						ch = ' ';
				static const char* const FACES[] = {"title-bold", "title", "body", "body-strong"}; // Face order, font ids
				const float fullWidth = traceSource ? traceWidth : w, fullSize = traceSource ? traceSize : size;
				traceLines += line + "\t" + std::to_string((int)(traceBox / R + .5f)) + "\t" + std::to_string((int)(fullWidth / R + .5f)) + "\t" +
							  std::to_string((int)(fullSize / R + .5f)) + "\t" + FACES[face] + "\n";
			}
			return w;
		}

		unsigned int texture(const char* id)
		{
			auto it = textures.find(id);
			if (it != textures.end())
				return it->second;
			unsigned int tex = 0;
			if (bv2::assetKnown(id))
				tex = dktCreateTextureFromFile(bv2::assetPath(id), DKT_FILTER_LINEAR);
			textures[id] = tex;
			return tex;
		}

		void image(unsigned int tex, float x, float y, float w, float h, float alpha)
		{
			if (!tex)
				return;
			glEnable(GL_TEXTURE_2D);
			glBindTexture(GL_TEXTURE_2D, tex);
			glColor4f(1, 1, 1, alpha);
			glBegin(GL_QUADS);
			glTexCoord2f(0, 1);
			glVertex2f(x, y);
			glTexCoord2f(0, 0);
			glVertex2f(x, y + h);
			glTexCoord2f(1, 0);
			glVertex2f(x + w, y + h);
			glTexCoord2f(1, 1);
			glVertex2f(x + w, y);
			glEnd();
		}

		void imagePart(unsigned int tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1)
		{
			if (!tex)
				return;
			glEnable(GL_TEXTURE_2D);
			glBindTexture(GL_TEXTURE_2D, tex);
			glColor4f(1, 1, 1, 1);
			glBegin(GL_QUADS);
			glTexCoord2f(u0, 1 - v0);
			glVertex2f(x, y);
			glTexCoord2f(u0, 1 - v1);
			glVertex2f(x, y + h);
			glTexCoord2f(u1, 1 - v1);
			glVertex2f(x + w, y + h);
			glTexCoord2f(u1, 1 - v0);
			glVertex2f(x + w, y);
			glEnd();
		}

		void glyph(const char* name, float x, float y, float size, const Colour& c)
		{
			const unsigned int tex = texture((std::string("textures/ui/") + name).c_str());
			if (!tex)
				return;
			glEnable(GL_TEXTURE_2D);
			glBindTexture(GL_TEXTURE_2D, tex);
			colour(c);
			glBegin(GL_QUADS);
			glTexCoord2f(0, 1);
			glVertex2f(x, y);
			glTexCoord2f(0, 0);
			glVertex2f(x, y + size);
			glTexCoord2f(1, 0);
			glVertex2f(x + size, y + size);
			glTexCoord2f(1, 1);
			glVertex2f(x + size, y);
			glEnd();
		}

		void tile(float x, float y, float size, bool amber)
		{
			const unsigned int tex = texture(amber ? "textures/ui/inset-amber" : "textures/ui/inset");
			if (!tex)
			{
				plate(x, y, size, size, amber ? AMBER : RAISED);
				return;
			}
			// 9-slice: one texel border at one window pixel, the 14 texel middle stretched
			const float p = hair();
			const float cut[4] = {0, 1 / 16.f, 15 / 16.f, 1};
			const float at[4] = {0, p, size - p, size};
			glEnable(GL_TEXTURE_2D);
			glBindTexture(GL_TEXTURE_2D, tex);
			glColor4f(1, 1, 1, 1);
			glBegin(GL_QUADS);
			for (int i = 0; i < 3; ++i)
				for (int j = 0; j < 3; ++j)
				{
					glTexCoord2f(cut[i], 1 - cut[j]);
					glVertex2f(x + at[i], y + at[j]);
					glTexCoord2f(cut[i], 1 - cut[j + 1]);
					glVertex2f(x + at[i], y + at[j + 1]);
					glTexCoord2f(cut[i + 1], 1 - cut[j + 1]);
					glVertex2f(x + at[i + 1], y + at[j + 1]);
					glTexCoord2f(cut[i + 1], 1 - cut[j]);
					glVertex2f(x + at[i + 1], y + at[j]);
				}
			glEnd();
		}

		void button(const char* label, float x, float y, float w, float h, Kind kind, State state, const char* icon)
		{
			const bool enabled = state != DISABLED;
			const Colour& fill = !enabled ? PANEL : kind == PRIMARY	  ? AMBER
												: kind == DESTRUCTIVE ? OIL
																	  : RAISED;
			plate(x, y, w, h, fill, kind == PRIMARY && enabled ? &AMBER : &STEEL);
			const float p = hair();
			if (state == HOVER)
				flat(x + p, y + p, w - 2 * p, h - 2 * p, INK, .10f);
			if (state == ACTIVE)
				flat(x + p, y + h - 5 * R, w - 2 * p, 4 * R, kind == PRIMARY ? OUTLINE : AMBER);
			if (state == FOCUS)
				border(x - 3 * R, y - 3 * R, w + 6 * R, h + 6 * R, AMBER);
			const Colour& ink = enabled ? (kind == PRIMARY ? OIL : INK) : DIM;
			const float iconShift = icon ? 12 * R : 0;
			if (icon)
				glyph(icon, x + 13 * R, y + (h - 23 * R) / 2, 23 * R, ink);
			// labels are upper case in the mock-ups; callers pass them so
			fitText(w - 2 * iconShift - 16 * R, label, x + w / 2 + iconShift, y + (h - 35 * R) / 2, 32 * R, HEADING, ink, CENTRE, state);
		}

		void tab(const char* label, float x, float y, float w, State state, float size)
		{
			// no plate behind a tab (owner, playtest): the ink and the amber underline show its state
			const Colour& ink = state == ACTIVE ? AMBER : state == NORMAL || state == DISABLED ? DIM
																							   : INK;
			fitText(w, label, x + w / 2, y + 7 * R, size, HEADING, ink, CENTRE, state);
			if (state == ACTIVE)
				flat(x, y + 47 * R, w, 3 * R, AMBER);
			if (state == FOCUS)
				border(x, y, w, 50 * R, AMBER);
		}

		void field(const char* value, float x, float y, float w, float h, State state, FieldKind kind, bool placeholder)
		{
			const bool hot = state == FOCUS || state == ACTIVE;
			plate(x, y, w, h, state == DISABLED ? PANEL : RAISED, hot ? &AMBER : &STEEL);
			const float p = hair();
			if (state == HOVER)
				flat(x + p, y + p, w - 2 * p, h - 2 * p, INK, .07f);
			if (state == ACTIVE)
				flat(x, y + h - 3 * R, w, 3 * R, AMBER);
			if (state == FOCUS)
				border(x - 2 * R, y - 2 * R, w + 4 * R, h + 4 * R, AMBER);
			const Colour& ink = placeholder || state == DISABLED ? DIM : INK;
			if (kind == FIELD_CYCLE)
			{
				flat(x + 40 * R, y, p, h, STEEL);
				flat(x + w - 40 * R, y, p, h, STEEL);
				glyph("left", x + 8 * R, y + (h - 24 * R) / 2, 24 * R, ink);
				glyph("right", x + w - 32 * R, y + (h - 24 * R) / 2, 24 * R, ink);
				fitText(w - 80 * R, value, x + w / 2, y + (h - 30 * R) / 2, 23 * R, BODY, ink, CENTRE, state);
				return;
			}
			boxedText(w - (kind == FIELD_NUMBER ? 47 : 24) * R, value, x + 12 * R, y + (h - 30 * R) / 2, 24 * R, BODY, ink, LEFT);
			if (kind == FIELD_NUMBER)
			{
				flat(x + w - 35 * R, y, p, h, STEEL);
				line(x + w - 35 * R, y + h / 2, x + w);
				glyph("up", x + w - 26 * R, y + R, 17 * R, ink);
				glyph("down", x + w - 26 * R, y + h / 2 + 2 * R, 17 * R, ink);
			}
		}

		void check(float x, float y, bool checked, State state)
		{
			const float s = 27 * R;
			plate(x, y, s, s, checked && state != DISABLED ? AMBER : RAISED, state == FOCUS ? &AMBER : &STEEL);
			if (state == HOVER)
				flat(x + R, y + R, s - 2 * R, s - 2 * R, INK, .12f);
			if (checked)
				glyph("check", x + 3 * R, y + 3 * R, 21 * R, state == DISABLED ? DIM : OIL);
		}

		void chip(const char* label, float x, float y, float w, float h, State state)
		{
			const bool hot = state == FOCUS || state == ACTIVE;
			plate(x, y, w, h, state == DISABLED ? PANEL : RAISED, hot ? &AMBER : &STEEL);
			if (state == HOVER)
				flat(x + R, y + R, w - 2 * R, h - 2 * R, INK, .08f);
			const Colour& ink = state == DISABLED ? DIM : state == ACTIVE ? AMBER
																		  : INK;
			fitText(w - 8 * R, label, x + w / 2, y + (h - 26 * R) / 2, 22 * R, BODY_STRONG, ink, CENTRE, state);
		}

		void optionRow(float x, float y, float w, float h, State state)
		{
			flat(x, y, w, h, state == ACTIVE || state == HOVER ? RAISED : PANEL, state == NORMAL ? .88f : 1);
			line(x, y + h - hair(), x + w);
			if (state == ACTIVE)
				flat(x, y, 4 * R, h, AMBER);
			if (state == FOCUS)
				border(x, y, w, h, AMBER);
		}

		void slider(float fraction, float x, float y, float len, State state)
		{
			const float pos = x + len * fraction;
			flat(x, y + 19 * R, len, 4 * R, STEEL);
			flat(x, y + 19 * R, len * fraction, 4 * R, state == DISABLED ? STEEL : AMBER);
			plate(pos - 7 * R, y + 10 * R, 14 * R, 22 * R, state == DISABLED ? PANEL : AMBER, state == FOCUS ? &INK : &STEEL);
			if (state == HOVER)
				flat(pos - 6 * R, y + 11 * R, 12 * R, 20 * R, INK, .3f);
			if (state == FOCUS)
				border(x - 3 * R, y + 5 * R, len + 6 * R, 32 * R, AMBER);
		}

		int pageWidth()
		{
			return u(std::min(gridWidth() / R - 180, 1540.f));
		}

		int pageLeft()
		{
			return (int)(LEGACY_W / 2) - pageWidth() / 2;
		}

		void pageTitle(const char* title, const char* description, float x, float y)
		{
			CString upper(title);
			bv2::upperFontText(upper.s);
			text(upper.s, x, y + 25 * R, 72 * R, TITLE);
			text(description, x, y + 102 * R, 27 * R, BODY, DIM);
		}
	}
}
