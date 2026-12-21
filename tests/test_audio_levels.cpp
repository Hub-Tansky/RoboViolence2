// ROBO-363: one default music level for menu and match, effects at 30% (game/src/AudioLevels.h).
#include "AudioLevels.h"

#include <cstdio>

int main()
{
	int failures = 0;
	auto check = [&](bool ok, const char* what)
	{ if (!ok) std::printf("FAIL %s\n", what), ++failures; };

	check(audio::kDefaultEffectsVolume == 0.3f, "effects default to 30%");
	check(audio::musicVolume(audio::kDefaultMusicVolume) == 61, "default music is the old in-game level (60/255, rounded)");
	check(audio::musicVolume(1.0f) == 255, "full music volume");
	check(audio::musicVolume(0.0f) == 0, "music off");
	check(audio::musicVolume(-1.0f) == 0, "negative clamps to 0");
	check(audio::musicVolume(5.0f) == 255, "above 1 clamps to 255");

	if (failures == 0)
		std::printf("audio_levels: all passed\n");
	return failures ? 1 : 0;
}
