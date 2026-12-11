// The noir interface kit (ROBO-263, GUI round 7): palette, fonts, glyphs and the drawing of every control state, in
// grid units (UiGrid.h). The round 7 mock-ups are drawn at 1080p reference pixels; R turns one into grid units, so a
// mock-up's numbers port as R * n. Draw inside ui::pushOrtho(ui::ANCHOR_LEFT): x counts from the grid's left edge.
#pragma once

#include <string>

namespace ui
{
	namespace kit
	{
		const float R = 600.0f / 1080.0f; // grid units per 1080p reference pixel
		inline int u(float px)
		{
			return (int)(px * R + .5f);
		} // a mock-up length in whole grid units

		// A menu page fills the content column between the header band (179 px) and the footer (992 px); the column is
		// min(W - 180, 1540) px wide, centred. pageLeft is in the 800 wide layout's x, which top-level controls centre.
		const int PAGE_TOP = 99, PAGE_H = 452;
		int pageWidth();
		int pageLeft();
		// The page's title and description, as in the round 7 shell (top-left of the page at x, y)
		void pageTitle(const char* title, const char* description, float x, float y);

		struct Colour
		{
			float r, g, b;
		};
		extern const Colour PANEL, RAISED, STEEL, INK, DIM, OUTLINE, AMBER, BLUE, RED, OIL;

		enum Face
		{
			TITLE, // Teko Bold
			HEADING, // Teko SemiBold: headings, tabs, buttons
			BODY, // Barlow Semi Condensed Medium
			BODY_STRONG // Barlow Semi Condensed SemiBold
		};
		enum Align
		{
			LEFT,
			CENTRE,
			RIGHT
		};
		enum Kind
		{
			PRIMARY,
			SECONDARY,
			DESTRUCTIVE
		};
		enum State
		{
			NORMAL,
			HOVER,
			ACTIVE, // selected
			FOCUS, // keyboard focus
			DISABLED
		};
		enum FieldKind
		{
			FIELD_TEXT,
			FIELD_CYCLE, // < value >
			FIELD_NUMBER // value with up and down steppers
		};

		// Loads the fonts (asset ids fonts/title, fonts/title-bold, fonts/body, fonts/body-strong; fonts/babo when the
		// art pack lacks them) and frees them with the textures
		void load();
		void unload();

		float hair(); // one window pixel in grid units: borders and lines

		void flat(float x, float y, float w, float h, const Colour& c, float alpha = 1);
		void border(float x, float y, float w, float h, const Colour& c);
		void plate(float x, float y, float w, float h, const Colour& fill, const Colour* edge = &STEEL, float alpha = 1);
		void line(float x1, float y, float x2, const Colour& c = STEEL);

		// Text whose em is `size` grid units (a CSS font size), top at y as in the mock-ups (baseline at y + 0.83 size).
		// outline draws the dark edge used over the live game; colour codes in s colour the text, not the edge. Returns
		// the width.
		float text(const char* s, float x, float y, float size, Face face = BODY, const Colour& c = INK, Align a = LEFT,
				   bool outline = false);
		float textWidth(const char* s, float size, Face face = BODY);
		// Text trace for the translation kit (ROBO-318): while on, every text() call is kept with its box width (0 when it
		// has none) for takeTextTrace, as TSV lines "text, box, width, size, face" (1080p pixels; a fitted label's
		// width and size before fitting; face as its font id)
		void startTextTrace();
		std::string takeTextTrace();
		// Labels of buttons, tabs, chips and cycle fields fit their box (ROBO-319): shrink to 80 %, then cut with "...".
		// The full text of a cut label under the mouse this frame, for the menu tooltip; clears it
		std::string takeCutHover();
		// Whether the mouse is over the control drawn next: CControl sets it before its kit calls and its Paint and
		// clears it after; a fitted label also clears it
		void setPointerOver(bool over);
		// Binds the face for dkfPrint at that size: returns its line height and sets top, the y to print at
		float bind(Face face, float size, float y, float& top);

		// Textures by asset id, loaded once; 0 when the id has no file
		unsigned int texture(const char* id);
		void image(unsigned int tex, float x, float y, float w, float h, float alpha = 1);
		// The part u0..u1, v0..v1 of a texture (v from the top)
		void imagePart(unsigned int tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1);
		// A glyph (textures/ui/<name>, white on transparent) tinted with c
		void glyph(const char* name, float x, float y, float size, const Colour& c = INK);
		// The 16 px inset tile (textures/ui/inset, inset-amber) as a 9-slice square
		void tile(float x, float y, float size, bool amber);

		void button(const char* label, float x, float y, float w, float h, Kind kind, State state, const char* icon = nullptr);
		void tab(const char* label, float x, float y, float w, State state, float size = 34 * R);
		void field(const char* value, float x, float y, float w, float h, State state, FieldKind kind = FIELD_TEXT,
				   bool placeholder = false);
		void check(float x, float y, bool checked, State state);
		void chip(const char* label, float x, float y, float w, float h, State state);
		void optionRow(float x, float y, float w, float h, State state);
		void slider(float fraction, float x, float y, float len, State state);
	}
}
