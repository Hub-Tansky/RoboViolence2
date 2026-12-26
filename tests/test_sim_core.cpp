// ROBO-012: the rules run without rendering, audio, UI or network, from player commands and one seed per game.
//   test_sim_core move            a player driven by PlayerCommand accelerates, stops at walls and slides on ice
//   test_sim_core record <file>   plays a match and writes its inputs and what each tick did
//   test_sim_core replay <file>   feeds those inputs to a new server: the match must go the same way, tick for tick
#include "server_harness.h"

#include "Console.h"
#include "Game.h"
#include "GameVar.h"
#include "Map.h"
#include "Scene.h"
#include "Server.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <string>
#include <utility>

extern Scene* scene;

namespace
{
	const float FRAME = 1 / 30.0f;
	const int MATCH_TICKS = 30 * 60;
	const uint32_t SEED = 12;

	Game& game()
	{
		return *scene->server->game;
	}

	// One frame of `self`, moved as its own client would: `at` is that client's position, not the server's
	void moveFrame(Player& self, CoordFrame& at, const PlayerCommand& command)
	{
		std::swap(self.currentCF, at);
		const CoordFrame last = self.lastCF;
		self.lastCF = self.currentCF;
		self.advance(FRAME);
		self.accelerate(command, FRAME);
		self.limitSpeed();
		game().collide(self);
		self.lastCF = last;
		std::swap(self.currentCF, at);
	}

	void movement()
	{
		console->sendCommand("set sv_bots 0");
		Player& self = *game().players[harness::slotOf(harness::spawned(WEAPON_SMG))];
		CoordFrame at = self.currentCF;
		PlayerCommand right;
		right.move = CVector3f(1, 0, 0);
		float fastest = 0;
		for (int i = 0; i < 30 * 30; ++i)
		{
			moveFrame(self, at, right);
			fastest = std::fmax(fastest, at.vel.length());
			const Map& map = *game().map;
			CHECK(map.cells[(int)at.position[1] * map.size[0] + (int)at.position[0]].passable);
		}
		CHECK(fastest > 3.0f && fastest <= 3.2501f);
		// 30 s to the right end at a wall: the ball stays there
		const float wall = at.position[0];
		moveFrame(self, at, right);
		CHECK(std::fabs(at.position[0] - wall) < 0.1f);

		// Without input the ball stops within a second, and on snow later
		Map& map = *game().map;
		float left[2];
		for (int ice = 0; ice < 2; ++ice)
		{
			if (ice)
			{
				console->sendCommand("set sv_slideOnIce true");
				map.theme = THEME_SNOW;
				for (int c = 0; c < map.size[0] * map.size[1]; ++c)
					map.cells[c].splater[0] = 1;
			}
			at = self.currentCF;
			at.vel = CVector3f(3, 0, 0);
			for (int i = 0; i < 24; ++i)
				moveFrame(self, at, PlayerCommand());
			left[ice] = at.vel.length();
		}
		CHECK(left[0] == 0);
		CHECK(left[1] > 0);
	}

	// The recording: SEED, then per tick the client messages that came in and what the tick did (playTick), sizes first
	template <typename T>
	void put(std::string& out, const T& value)
	{
		out.append((const char*)&value, sizeof(value));
	}
	template <typename T>
	T get(std::istream& in)
	{
		T value = {};
		in.read((char*)&value, sizeof(value));
		return value;
	}

	struct Input
	{
		UINT4 from;
		int typeID; // 0 = connects, -1 = leaves
		std::vector<char> data;
	};

	void apply(const Input& input)
	{
		if (input.typeID == 0)
			harness::queueConnect(input.from);
		else if (input.typeID == -1)
			harness::disconnect(input.from);
		else
			harness::queueMessage(input.from, input.typeID, input.data.data(), (int)input.data.size());
	}

	// Runs a tick. Returns what it did: every message's type, receiver and size, and where the match stands. Not the
	// messages' bytes: a join carries a secret nonce, and some structs have bytes the server never sets.
	std::string playTick()
	{
		harness::tick();
		std::string out;
		for (const harness::SentPacket& p : harness::sent())
		{
			put(out, p.typeID);
			put(out, p.destination);
			put(out, (uint32_t)p.data.size());
		}
		harness::sent().clear();
		for (int i = 0; i < MAX_PLAYER; ++i)
		{
			const Player* p = game().players[i];
			if (!p)
				continue;
			put(out, p->playerID);
			put(out, p->status);
			put(out, p->kills);
			put(out, p->deaths);
			if (p->status != PLAYER_STATUS_ALIVE)
				continue; // the rest is set at the spawn
			put(out, p->life);
			for (int k = 0; k < 3; ++k)
			{
				put(out, p->currentCF.position[k]);
				put(out, p->currentCF.vel[k]);
				put(out, p->currentCF.mousePosOnMap[k]);
			}
		}
		for (const Projectile* p : game().projectiles)
			for (int k = 0; k < 3; ++k)
				put(out, p->currentCF.position[k]);
		put(out, game().blueScore);
		put(out, game().redScore);
		return out;
	}

	void begin(uint32_t seed)
	{
		game().random.seed(seed);
		console->sendCommand("set sv_bots 6");
		harness::sent().clear();
	}

	template <typename T>
	Input message(UINT4 from, int typeID, const T& m)
	{
		return {from, typeID, std::vector<char>((const char*)&m, (const char*)&m + sizeof(m))};
	}

	// One human among the bots: joins, spawns, runs around a square and shoots, and leaves before the end
	std::vector<Input> script(int tick, CoordFrame& at)
	{
		const UINT4 me = 1;
		std::vector<Input> in;
		const int slot = harness::slotOf(me);
		if (tick == 0)
			in.push_back({me, 0, {}});
		if (tick == MATCH_TICKS - 60)
			in.push_back({me, -1, {}});
		if (slot < 0 || tick >= MATCH_TICKS - 60)
			return in;
		Player& self = *game().players[slot];
		if (tick == 2)
		{
			in.push_back(message(me, NET_CLSV_GAMEVERSION_ACCEPTED, net_clsv_gameversion_accepted()));
			net_clsv_svcl_player_info info = {};
			std::strcpy(info.playerName, "Tester");
			in.push_back(message(me, NET_CLSV_SVCL_PLAYER_INFO, info));
		}
		if (tick == 4)
			in.push_back(message(me, NET_CLSV_SVCL_TEAM_REQUEST, net_clsv_svcl_team_request())); // blue
		if (tick % 30 == 0)
		{
			net_clsv_pong pong = {};
			pong.playerID = (int8_t)slot;
			in.push_back(message(me, NET_CLSV_PONG, pong));
		}
		if (self.status != PLAYER_STATUS_ALIVE)
		{
			net_clsv_spawn_request spawn = {};
			spawn.playerID = (int8_t)slot;
			spawn.weaponID = WEAPON_SMG;
			spawn.meleeID = WEAPON_KNIVES;
			if (tick % 30 == 10)
				in.push_back(message(me, NET_CLSV_SPAWN_REQUEST, spawn));
			at = self.currentCF;
			return in;
		}
		if (self.timeAlive < 2 * FRAME)
			at = self.currentCF;
		PlayerCommand command;
		const int side = tick / 45 % 4;
		command.move = CVector3f((float)(side == 0) - (float)(side == 2), (float)(side == 1) - (float)(side == 3), 0);
		command.aim = at.position + command.move * 5;
		command.shoot = tick % 6 == 0;
		moveFrame(self, at, command);
		net_clsv_svcl_player_coord_frame frame = {};
		frame.playerID = (int8_t)slot;
		frame.babonetID = (int32_t)me;
		frame.frameID = tick;
		frame.camPosZ = 7;
		for (int k = 0; k < 3; ++k)
		{
			frame.position[k] = (int16_t)(at.position[k] * 100);
			frame.vel[k] = (int8_t)(at.vel[k] * 10);
			frame.mousePos[k] = (int16_t)(command.aim[k] * 100);
		}
		in.push_back(message(me, NET_CLSV_SVCL_PLAYER_COORD_FRAME, frame));
		if (command.shoot)
		{
			net_clsv_player_shoot shot = {};
			shot.playerID = (int8_t)slot;
			shot.weaponID = WEAPON_SMG;
			for (int k = 0; k < 3; ++k)
				shot.p1[k] = frame.position[k], shot.p2[k] = frame.mousePos[k];
			in.push_back(message(me, NET_CLSV_PLAYER_SHOOT, shot));
		}
		return in;
	}

	void record(const char* file)
	{
		std::string out;
		put(out, SEED);
		begin(SEED);
		CoordFrame at;
		size_t shots = 0;
		for (int tick = 0; tick < MATCH_TICKS; ++tick)
		{
			const std::vector<Input> in = script(tick, at);
			put(out, (uint32_t)in.size());
			for (const Input& i : in)
			{
				put(out, i.from);
				put(out, i.typeID);
				put(out, (uint32_t)i.data.size());
				out.append(i.data.begin(), i.data.end());
				shots += i.typeID == NET_CLSV_PLAYER_SHOOT;
				apply(i);
			}
			const std::string done = playTick();
			put(out, (uint32_t)done.size());
			out += done;
		}
		int kills = 0;
		for (int i = 0; i < MAX_PLAYER; ++i)
			kills += game().players[i] ? game().players[i]->kills : 0;
		CHECK(shots > 50 && kills > 0); // the human lived for a while, and it was a fight
		std::ofstream(file, std::ios::binary) << out;
	}

	void replay(const char* file)
	{
		std::ifstream in(file, std::ios::binary);
		CHECK((bool)in);
		begin(get<uint32_t>(in));
		for (int tick = 0; in && tick < MATCH_TICKS; ++tick)
		{
			for (uint32_t n = get<uint32_t>(in); n > 0 && in; --n)
			{
				Input i;
				i.from = get<UINT4>(in);
				i.typeID = get<int>(in);
				i.data.resize(get<uint32_t>(in));
				in.read(i.data.data(), (std::streamsize)i.data.size());
				apply(i);
			}
			std::string want(get<uint32_t>(in), '\0');
			in.read(&want[0], (std::streamsize)want.size());
			const std::string got = playTick();
			if (got != want)
			{
				std::printf("tick %d: the replayed match differs from the recorded one\n", tick);
				CHECK(got == want);
				return;
			}
		}
		CHECK((bool)in);
	}
}

int main(int argc, char** argv)
{
	const std::string mode = argc > 1 ? argv[1] : "";
	if ((mode != "move" && argc < 3) || !harness::start(argv[0]))
	{
		std::printf("FAIL: usage or server start\n");
		return 1;
	}
	if (mode == "move")
		movement();
	else if (mode == "record")
		record(argv[2]);
	else
		replay(argv[2]);
	harness::stop();
	if (harness::failures() == 0)
		std::printf("ok: %s\n", mode.c_str());
	return harness::failures();
}
