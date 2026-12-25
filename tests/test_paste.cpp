// ROBO-161: Ctrl+V and Cmd+V: the clipboard's text reaches the main loop's textWrite() as font bytes, without control characters.
#include "FontCodes.h"
#include "dkw.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <string>

namespace
{
	struct Loop : CMainLoopInterface
	{
		std::string typed;
		void paint() override {}
		void textWrite(unsigned int c) override { typed += (char)c; }
	};
}

int main()
{
	Loop loop;
	char title[] = "test_paste";
	// The dummy video driver has no OpenGL window, so dkwInit fails, but only after it took the loop and started SDL video
	dkwInit(64, 64, 32, title, &loop, false);
	if (!SDL_SetClipboardText("Caf\xC3\xA9\r\n\tbot"))
	{
		printf("FAIL: no clipboard: %s\n", SDL_GetError());
		return 1;
	}
	SDL_Event key = {};
	key.type = SDL_EVENT_KEY_DOWN;
	key.key.down = true;
	key.key.scancode = SDL_SCANCODE_V;
	for (SDL_Keymod mod : {SDL_KMOD_LCTRL, SDL_KMOD_LGUI})
	{
		key.key.mod = mod;
		SDL_PushEvent(&key);
	}
	dkwUpdate();
	SDL_Quit();
	const std::string pasted = std::string("Caf") + (char)bv2::fontByteFor(0xE9) + "bot";
	if (loop.typed != pasted + pasted)
	{
		printf("FAIL: pasted \"%s\"\n", loop.typed.c_str());
		return 1;
	}
	printf("ok: paste\n");
	return 0;
}
