// Phase B step 5, ASan: playing a missing music file many times doesn't race miniaudio's stream job thread (R20), and
// deleting a sound after dksShutDown doesn't touch the freed engine (teardown). ROBO-216: with every voice busy with
// 3D sounds (a firefight), a 2D event sound such as the CTF score cheer still plays. Without audio hardware
// miniaudio uses its null device.
#include "dks.h"

#include <chrono>
#include <cstdio>
#include <thread>

// ROBO-216: 16 voices (the s_maxSoftwareChannels default) all held by long 3D sounds, then a 2D cheer
static int voiceStarvation(char* ogg) // 30 s long, so nothing ends while the test runs
{
	dksInit(44100, 16);
	DksSound* shot = dksCreateSoundFromFile(ogg, false);
	DksSound* cheer = dksCreateSoundFromFile(ogg, false);
	DksSound* weather = dksCreateSoundFromFile(ogg, true);
	if (!shot || !cheer || !weather)
	{
		std::printf("FAIL: %s didn't load\n", ogg);
		return 1;
	}
	int fail = 0;
	int rain = dksPlaySound(weather, -1, 50); // a looping 2D voice, never stolen
	CVector3f pos(1, 2, 0);
	int shots[15];
	for (int i = 0; i < 15; ++i)
		shots[i] = dksPlay3DSoundPitch(shot, 5, pos, 255, 1.0f);
	int lateShot = dksPlay3DSoundPitch(shot, 5, pos, 255, 1.0f);
	if (lateShot < 0)
	{
		std::printf("FAIL: a 3D sound with every voice busy was dropped, it should take the oldest 3D voice\n");
		fail = 1;
	}
	else if ((lateShot & 0xFF) != (shots[0] & 0xFF))
	{
		std::printf("FAIL: a 3D sound took a newer 3D voice, not the oldest\n");
		fail = 1;
	}
	int cheerHandle = dksPlaySound(cheer, -1, 255);
	if (cheerHandle < 0)
	{
		std::printf("FAIL: the 2D score cheer was dropped with every voice busy with 3D sounds\n");
		fail = 1;
	}
	else if ((cheerHandle & 0xFF) != (shots[1] & 0xFF))
	{
		std::printf("FAIL: the 2D cheer took a newer 3D voice, not the oldest\n");
		fail = 1;
	}
	// 14 more 2D sounds take the 14 remaining 3D voices, the 15th the oldest one-shot 2D voice (the first cheer);
	// none takes the looping one
	int last = -1;
	for (int i = 0; i < 15; ++i)
	{
		last = dksPlaySound(cheer, -1, 255);
		if (last < 0 || (last & 0xFF) == (rain & 0xFF))
		{
			std::printf("FAIL: a 2D sound was dropped or took the looping voice\n");
			fail = 1;
		}
	}
	if (last >= 0 && cheerHandle >= 0 && (last & 0xFF) != (cheerHandle & 0xFF))
	{
		std::printf("FAIL: with only 2D voices left, a 2D sound didn't take the oldest one\n");
		fail = 1;
	}
	if (dksPlay3DSoundPitch(shot, 5, pos, 255, 1.0f) >= 0)
	{
		std::printf("FAIL: a 3D sound took a 2D voice\n");
		fail = 1;
	}
	dksStopSound(rain);
	if (dksPlaySound(weather, -1, 50) < 0)
	{
		std::printf("FAIL: no voice after stopping one\n");
		fail = 1;
	}
	dksShutDown();
	return fail;
}

// ROBO-233: an OGG loads as a sound effect and as music
static int oggLoads(const char* ogg)
{
	dksInit(44100, 16);
	int fail = 0;
	DksSound* sound = dksCreateSoundFromFile((char*)ogg, false);
	if (dksPlaySound(sound, -1, 255) < 0)
	{
		std::printf("FAIL: %s didn't load as a sound effect\n", ogg);
		fail = 1;
	}
	dksPlayMusic((char*)ogg, -1, 200);
	if (!dksIsMusicPlaying())
	{
		std::printf("FAIL: %s didn't play as music\n", ogg);
		fail = 1;
	}
	dksStopMusic();
	if (dksIsMusicPlaying())
	{
		std::printf("FAIL: music still playing after dksStopMusic\n");
		fail = 1;
	}
	dksShutDown();
	dksDeleteSound(sound);
	return fail;
}

int main(int argc, char** argv)
{
	if (argc < 2 || voiceStarvation(argv[1]) || oggLoads(argv[1]))
		return 1;

	dksInit(44100, 32);
	for (int i = 0; i < 200; ++i)
	{
		dksPlayMusic((char *)"no-such-dir/Menu.ogg", -1, 200);
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
	dksStopMusic();

	DksSound* sound = dksCreateSoundFromFile(argv[1], false);
	if (!sound)
	{
		std::printf("FAIL: no audio engine or the OGG didn't load, so nothing was tested\n");
		return 1;
	}
	dksShutDown();
	dksDeleteSound(sound); // what the global menus do at exit
	std::printf("ok: voice stealing, OGG sound and music, missing music, delete after shutdown\n");
	return 0;
}
