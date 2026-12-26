// The score table stays sv_scoreTableTime seconds after a finished map and after `changemap` (ROBO-416).
#include "server_harness.h"
#include "Console.h"
#include "Game.h"
#include "GameVar.h"
#include "Scene.h"
#include "Server.h"

#include <cmath>

extern Scene* scene;

namespace
{
	Game& game()
	{
		return *scene->server->game;
	}

	// Seconds until the next map plays, 100 if it never does
	float tableTime()
	{
		int frames = 0;
		for (; game().roundState != GAME_PLAYING && frames < 3000; ++frames)
			harness::tick();
		return frames / 30.0f;
	}

	bool isAbout(float seconds, float expected)
	{
		return std::fabs(seconds - expected) < 0.1f;
	}

	float afterChangemap()
	{
		console->sendCommand("changemap DirtyTroll");
		CHECK(game().roundState == GAME_MAP_CHANGE);
		return tableTime();
	}

	float afterFinishedMap()
	{
		game().gameTimeLeft = 0.01f; // the match time runs out on the next frame
		harness::tick(2);
		CHECK(game().roundState != GAME_PLAYING);
		return tableTime();
	}
}

int main(int, char** argv)
{
	if (!harness::start(argv[0]))
	{
		std::printf("FAIL: server did not start\n");
		return 1;
	}
	harness::tick(30);

	CHECK(gameVar.sv_scoreTableTime == 5.5f); // the launch script doesn't set it
	CHECK(isAbout(afterChangemap(), 5.5f));
	CHECK(isAbout(afterFinishedMap(), 5.5f));

	console->sendCommand("set sv_scoreTableTime 2");
	CHECK(isAbout(afterChangemap(), 2));
	CHECK(isAbout(afterFinishedMap(), 2));

	// Outside the limits the value stays as it was; 0 would never change the map
	for (const char* command : {"set sv_scoreTableTime 0", "set sv_scoreTableTime 61"})
	{
		console->sendCommand(command);
		CHECK(gameVar.sv_scoreTableTime == 2);
	}

	harness::stop();
	if (!harness::failures())
		std::printf("ok: score table time\n");
	return harness::failures() ? 1 : 0;
}
