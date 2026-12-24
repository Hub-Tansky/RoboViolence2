// ROBO-360: the server sends each human every other living player's position every tick (30 Hz), bots included,
// whatever the population or the human's ping. BV2 sent every max(avgPing, sv_minSendInterval + players / 8) ticks:
// 10 Hz once eight slots were taken, bots counted. Minibots, ping reports and timer sync keep that schedule.
#include "server_harness.h"

#include "Console.h"
#include "Game.h"
#include "GameVar.h"
#include "Scene.h"
#include "Server.h"
#include "netPacket.h"

#include <cstdio>
#include <cstring>
#include <vector>

extern Scene* scene;

namespace
{
	Game& game()
	{
		return *scene->server->game;
	}

	std::vector<UINT4> humans;
	int pingTicks = 0; // the round trip each human reports

	// The harness client never answers pings: answer for it, as a client with a pingTicks round trip would
	void heartbeat()
	{
		for (UINT4 id : humans)
		{
			const int s = harness::slotOf(id);
			if (s < 0)
				continue;
			Player* p = game().players[s];
			p->waitForPong = false, p->currentPingFrame = 0, p->ping = pingTicks;
		}
	}

	struct Window
	{
		int frames[MAX_PLAYER][MAX_PLAYER] = {}; // [recipient slot][subject slot] coord frames
		int timerSync[MAX_PLAYER] = {};
		int toBotsOrSelf = 0;
		bool aliveThroughout[MAX_PLAYER] = {};
	};

	int slotOfDestination(INT4 d)
	{
		for (int i = 0; i < MAX_PLAYER; ++i)
			if (game().players[i] && game().players[i]->babonetID == d)
				return i;
		return -1;
	}

	// 30 ticks; `interrupt` keeps the first human's link looking dead (no pong for more than 30 ticks). Bots fight and
	// die: measures again, up to `retries` times, until two of them lived through the window (ROBO-364)
	Window measure(bool interrupt = false, int retries = 20)
	{
		Window w;
		for (int i = 0; i < MAX_PLAYER; ++i)
			w.aliveThroughout[i] = game().players[i] && game().players[i]->status == PLAYER_STATUS_ALIVE;
		harness::sent().clear();
		for (int t = 0; t < 30; ++t)
		{
			heartbeat();
			if (interrupt)
			{
				Player* p = game().players[harness::slotOf(humans[0])];
				p->waitForPong = true, p->currentPingFrame = 40;
			}
			harness::tick();
			for (int i = 0; i < MAX_PLAYER; ++i)
				w.aliveThroughout[i] = w.aliveThroughout[i] && game().players[i] && game().players[i]->status == PLAYER_STATUS_ALIVE;
		}
		for (const harness::SentPacket& p : harness::sent())
		{
			const int to = slotOfDestination(p.destination);
			if (p.typeID == NET_SVCL_SYNCHRONIZE_TIMER && to >= 0)
				++w.timerSync[to];
			if (p.typeID != NET_CLSV_SVCL_PLAYER_COORD_FRAME)
				continue;
			net_clsv_svcl_player_coord_frame f;
			std::memcpy(&f, p.data.data(), sizeof(f));
			if (to < 0 || game().players[to]->isBot || (UINT4)p.destination >= Server::BOT_BABONET_ID || f.playerID == to)
				++w.toBotsOrSelf;
			else if (f.playerID >= 0 && f.playerID < MAX_PLAYER)
				++w.frames[to][(int)f.playerID];
		}
		int bots = 0;
		for (int i = 0; i < MAX_PLAYER; ++i)
			bots += w.aliveThroughout[i] && game().players[i]->isBot;
		return bots < 2 && retries > 0 ? measure(interrupt, retries - 1) : w;
	}

	int slots()
	{
		int n = 0;
		for (int i = 0; i < MAX_PLAYER; ++i)
			n += game().players[i] != nullptr;
		return n;
	}

	// Every subject alive through the window reached `to` `expected` times; returns how many subjects were counted
	int expectEach(const Window& w, int to, int expected, const char* label)
	{
		int subjects = 0;
		for (int j = 0; j < MAX_PLAYER; ++j)
		{
			if (j == to || !w.aliveThroughout[j])
				continue;
			++subjects;
			if (w.frames[to][j] != expected)
				std::printf("%s: slot %d got %d frames of slot %d, want %d\n", label, to, w.frames[to][j], j, expected);
			CHECK(w.frames[to][j] == expected);
		}
		return subjects;
	}

	// Bots need a few seconds to spawn; let them, with the humans' links alive
	void settle(int frames)
	{
		for (int t = 0; t < frames; ++t)
			heartbeat(), harness::tick();
	}

	void checkRate(int wantSlots, int legacyInterval, const char* label)
	{
		CHECK(slots() == wantSlots);
		const Window w = measure();
		const int me = harness::slotOf(humans[0]);
		const int counted = expectEach(w, me, 30, label);
		CHECK(counted >= 2);
		CHECK(w.toBotsOrSelf == 0);
		// The old schedule still carries timer sync; an interval of 4 fits 30 ticks 7 or 8 times, by the tick phase
		CHECK(w.timerSync[me] == 30 / legacyInterval || w.timerSync[me] == (30 + legacyInterval - 1) / legacyInterval);
		std::printf("%s: %d slots, %d subjects at 30 per 30 ticks, timer sync %d\n", label, wantSlots, counted, w.timerSync[me]);
	}
}

int main(int, char** argv)
{
	if (!harness::start(argv[0]))
	{
		std::printf("FAIL: server did not start\n");
		return 1;
	}
	CHECK(gameVar.sv_positionEveryTick);
	console->sendCommand("set sv_maxPlayer 17"); // bots leave one slot free for a joining human

	// One human and six bots: seven slots, BV2's 15 Hz
	console->sendCommand("set sv_bots 7");
	harness::tick(2);
	humans.push_back(harness::spawned(WEAPON_SMG));
	settle(30 * 8);
	checkRate(7, 2, "7 slots");

	// Eight slots: BV2 dropped to 10 Hz
	console->sendCommand("set sv_bots 8");
	settle(30 * 8);
	checkRate(8, 3, "8 slots");

	// A higher average ping (6 ticks) slowed BV2's positions to 5 Hz; it now slows only timer sync
	pingTicks = 6;
	settle(130); // the average holds 60 samples, one every two ticks
	CHECK(game().players[harness::slotOf(humans[0])]->avgPing == 6);
	checkRate(8, 6, "8 slots, ping 6");
	pingTicks = 0;
	settle(130);

	// Either side of BV2's next threshold: 15 slots (every 3 ticks) and 16 (every 4)
	console->sendCommand("set sv_bots 15");
	settle(30 * 8);
	checkRate(15, 3, "15 slots");
	console->sendCommand("set sv_bots 16");
	settle(30 * 8);
	checkRate(16, 4, "16 slots");

	// An interrupted link gets no positions (nor timer sync) until it answers again
	{
		const Window w = measure(true);
		const int s = harness::slotOf(humans[0]);
		int got = 0;
		for (int j = 0; j < MAX_PLAYER; ++j)
			got += w.frames[s][j];
		CHECK(got == 0);
		CHECK(w.timerSync[s] == 0);
		const Window back = measure();
		CHECK(expectEach(back, s, 30, "recovered") >= 2);
	}

	// A second human replaces a bot: both get everyone every tick, each other included
	console->sendCommand("set sv_bots 8");
	settle(30 * 2);
	humans.push_back(harness::spawned(WEAPON_SMG));
	settle(30 * 8);
	{
		CHECK(slots() == 8);
		const Window w = measure();
		for (UINT4 id : humans)
			CHECK(expectEach(w, harness::slotOf(id), 30, "two humans") >= 2);
		CHECK(w.toBotsOrSelf == 0);
	}

	// Rollback: sv_positionEveryTick false brings back BV2's schedule (every 3 ticks at eight slots)
	console->sendCommand("set sv_positionEveryTick false");
	{
		const Window w = measure();
		const int s = harness::slotOf(humans[0]);
		CHECK(expectEach(w, s, 10, "legacy 8 slots") >= 2);
		CHECK(w.toBotsOrSelf == 0);
	}

	harness::stop();
	if (harness::failures() == 0)
		std::printf("ok: position rate\n");
	return harness::failures();
}
