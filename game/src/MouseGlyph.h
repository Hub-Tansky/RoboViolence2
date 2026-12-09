// ROBO-314: the Welcome screen's key chips show the mouse buttons as pictograms (textures/ui/mouse-left, mouse-right, mouse-middle) instead
// of the names Mouse1, Mouse2 and Mouse3. Other buttons, and chips elsewhere (Options), keep their names.
#ifndef MOUSEGLYPH_H
#define MOUSEGLYPH_H

#include <cstring>

namespace ui
{
	// The glyph for a key name (KeyManager::getKeyName), or nullptr when the name stays text
	inline const char* mouseGlyph(const char* keyName)
	{
		if (!keyName)
			return nullptr;
		if (std::strcmp(keyName, "Mouse1") == 0)
			return "mouse-left";
		if (std::strcmp(keyName, "Mouse2") == 0)
			return "mouse-right";
		if (std::strcmp(keyName, "Mouse3") == 0)
			return "mouse-middle";
		return nullptr;
	}
}

#endif
