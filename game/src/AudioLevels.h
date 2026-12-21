// Default audio levels and the music volume dksPlayMusic takes (ROBO-363).
#pragma once

namespace audio
{
	// Sound effects (s_masterVolume) and music (s_musicVolume) defaults, 0-1. 0.24 is 60/255, the old fixed in-game level.
	constexpr float kDefaultEffectsVolume = 0.3f;
	constexpr float kDefaultMusicVolume = 0.24f;

	// s_musicVolume (0-1) as dksPlayMusic's 0-255 volume, clamped; menu and in-game music both use it
	inline int musicVolume(float volume)
	{
		if (!(volume > 0.0f))
			return 0;
		if (volume >= 1.0f)
			return 255;
		return (int)(volume * 255.0f + 0.5f);
	}
}
