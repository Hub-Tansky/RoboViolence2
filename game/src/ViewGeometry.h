// How wide the 3D view is (it fills the window, ADR ROBO-366; a wider one shows more map sideways, ADR 0039),
// and how big text drawn in window pixels is (ROBO-128).
// Plain C++: tests/test_view_geometry.cpp drives it without a window.
#pragma once

namespace view
{
	const float ASPECT_4_3 = 1.333f;

	// How far the camera stays from the map's edges so the void past them stays off screen: 4 units top and bottom,
	// 5 left and right at 4:3, wider with the view
	const float CAMERA_MARGIN_X_4_3 = 5;
	const float CAMERA_MARGIN_Y = 4;

	// Size of a viewport in window pixels
	struct Rect
	{
		int w, h;
	};

	// This frame's viewport, the whole window (client only, defined in IntroScreen.cpp)
	Rect current();

	// Width over height of a viewport, the aspect the gameplay, scope and intro projections use; 4:3 for an empty window
	inline float aspect(const Rect & r)
	{
		return (r.w > 0 && r.h > 0) ? static_cast<float>(r.w) / static_cast<float>(r.h) : ASPECT_4_3;
	}

	// Keeps v at least margin inside [0, extent]; an extent narrower than both margins centres it
	inline float clampAxis(float v, float extent, float margin)
	{
		if (extent <= 2 * margin) return extent / 2;
		if (v < margin) return margin;
		if (v > extent - margin) return extent - margin;
		return v;
	}

	inline float clampCameraX(float x, float mapWidth, float viewAspect)
	{
		return clampAxis(x, mapWidth, CAMERA_MARGIN_X_4_3 / ASPECT_4_3 * viewAspect);
	}

	// The map editor's camera goes on to the map's right edge, so the tool panel over the right of the screen never hides
	// the last columns (ROBO-337)
	inline float clampEditorCameraX(float x, float mapWidth, float viewAspect)
	{
		return x > mapWidth / 2 ? (x < mapWidth ? x : mapWidth) : clampCameraX(x, mapWidth, viewAspect);
	}

	inline float clampCameraY(float y, float mapHeight)
	{
		return clampAxis(y, mapHeight, CAMERA_MARGIN_Y);
	}

	// Text drawn in window pixels (chat, game events, name tags) keeps the share of the screen it had at 800x600:
	// sizes such as r_chatTextSize mean "pixels at 600 lines" (ROBO-128). An empty window keeps the set size.
	const float HUD_TEXT_BASE_HEIGHT = 600;

	inline float hudTextScale(int resH)
	{
		return resH > 0 ? static_cast<float>(resH) / HUD_TEXT_BASE_HEIGHT : 1;
	}
}
