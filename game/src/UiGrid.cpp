// The interface grid of this frame's viewport (ROBO-305, UiGrid.h)
#include "UiGrid.h"
#include "Zeven.h"

namespace ui
{
	float gridWidth()
	{
		const view::Rect v = view::current();
		return gridWidth(v.w, v.h);
	}

	float shift(Anchor a)
	{
		return anchorShift(a, gridWidth());
	}

	int cursorX()
	{
		return static_cast<int>(toGridX(dkwGetCursorPos_main()[0], view::current()));
	}

	int cursorY()
	{
		return static_cast<int>(toGridY(dkwGetCursorPos_main()[1], view::current()));
	}

	void pushOrtho(Anchor a)
	{
		dkglPushOrtho(gridWidth(), GRID_H);
		glTranslatef(shift(a), 0, 0);
	}

	void popOrtho()
	{
		dkglPopOrtho();
	}

	void scissor(float x, float y, float w, float h)
	{
		const PixelRect r = toPixels(x, y, w, h, view::current());
		glScissor((GLint)r.x, (GLint)r.y, (GLsizei)(r.w + 1), (GLsizei)(r.h + 1));
	}
}
