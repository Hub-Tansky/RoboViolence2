// Bots for empty servers (ROBO-123): the roster rules, then bots on the in-process CTF server.
#include "server_harness.h"

#include "Bot.h"
#include "BotRoster.h"
#include "Console.h"
#include "Game.h"
#include "GameVar.h"
#include "Helper.h"
#include "Scene.h"
#include "Server.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <vector>
#include <string>

extern Scene* scene;

namespace
{
	Server& server()
	{
		return *scene->server;
	}
	Game& game()
	{
		return *scene->server->game;
	}

	int botsOn(int team)
	{
		int n = 0;
		for (int i = 0; i < MAX_PLAYER; ++i)
			if (game().players[i] && game().players[i]->isBot && game().players[i]->teamID == team)
				++n;
		return n;
	}

	// Where a bot of `team` is after 5 s from `from`, moved as Bot::update moves it, while others stand still: two
	// teammates at `mates`, or an enemy at `enemy`, which a hurt bot runs from
	bots::V2 walk(int team, bots::Role role, bots::V2 from, const bots::V2* mates, const bots::V2* enemy = 0)
	{
		bots::World w = bots::buildWorld(game());
		const int own = team == PLAYER_TEAM_BLUE ? 0 : 1;
		auto place = [&](int i, bots::V2 p)
		{ w.pos[i].set(p.x, p.y, 0.25f); };
		int slot = -1, matesLeft = mates ? 2 : 0, enemiesLeft = enemy ? 1 : 0;
		for (int i = 0; i < MAX_PLAYER; ++i)
		{
			w.alive[i] = false;
			if (!w.isBot[i])
				continue;
			if (w.team[i] == team && slot < 0)
				slot = i;
			else if (w.team[i] == team && matesLeft > 0)
				place(i, mates[--matesLeft]);
			else if (w.team[i] != team && enemiesLeft > 0)
				place(i, enemy[--enemiesLeft]);
			else
				continue;
			w.alive[i] = true;
		}
		CHECK(slot >= 0 && matesLeft == 0 && enemiesLeft == 0);
		if (slot < 0)
			return from;
		w.flagState[own] = -2;
		w.flagState[1 - own] = role == bots::CARRIER ? slot : -2;
		w.roles[own][slot] = role;
		w.defendPressure[own] = false;
		Player& self = *game().players[slot];
		const float life = self.life;
		self.life = enemy ? 0.2f : 1.0f;
		bots::Brain brain;
		CoordFrame cf;
		cf.position.set(from.x, from.y, 0.25f);
		const float dt = 1 / 30.0f;
		for (int frame = 0; frame < 5 * 30; ++frame)
		{
			w.pos[slot] = cf.position;
			const bots::Action act = bots::think(brain, w, slot, cf.position, self, dt);
			CoordFrame last;
			last = cf;
			cf.vel.set(act.velocity.x, act.velocity.y, 0);
			cf.position += cf.vel * dt;
			game().map->performCollision(last, cf, 0.25f);
			game().map->collisionClip(cf, 0.25f);
		}
		self.life = life;
		return {cf.position[0], cf.position[1]};
	}

	float apart(bots::V2 a, bots::V2 b)
	{
		return std::hypot(a.x - b.x, a.y - b.y);
	}

	// A random spot within `lo` to `hi` of `from` on both axes
	bots::V2 spot(std::mt19937& random, bots::V2 from, float lo, float hi)
	{
		bots::V2 p;
		p.x = from.x + lo + (hi - lo) * (random() % 1000) / 1000.0f;
		p.y = from.y + lo + (hi - lo) * (random() % 1000) / 1000.0f;
		return p;
	}

	// A player fits there
	bool open(bots::V2 p)
	{
		return apart(bots::resolveGoal(*game().map, p), p) == 0;
	}

	// Defenders and carriers get past two teammates standing beside them, from random spots of the map
	void passTeammates(const char* name, int tries)
	{
		console->sendCommand(CString("changemap %s", name));
		harness::tick(30 * 12); // the server changes map sv_scoreTableTime (5.5 s) after the command
		CHECK(game().map && game().map->mapName == name);
		Map& map = *game().map;
		std::mt19937 random(1);
		int walks = 0, stuck = 0;
		for (int i = 0; i < tries; ++i)
		{
			const int team = (int)(random() % 2);
			const bots::Role role = random() % 2 ? bots::CARRIER : bots::DEFENDER;
			const bots::V2 from = spot(random, {0, 0}, 1, map.size[0] - 1.0f); // the maps are square
			bots::V2 mates[2];
			for (bots::V2& m : mates)
				m = spot(random, from, -0.8f, 0.8f);
			const CVector3f& pod = map.flagPodPos[team == PLAYER_TEAM_BLUE ? 0 : 1];
			if (!open(from) || !open(mates[0]) || !open(mates[1]) || apart(from, {pod[0], pod[1]}) < 7)
				continue;
			++walks;
			if (apart(walk(team, role, from, mates), from) < 1)
			{
				++stuck;
				std::printf("stuck: %s team %d %s at %.2f,%.2f teammates %.2f,%.2f %.2f,%.2f\n", name, team, bots::roleName(role), from.x, from.y,
							mates[0].x, mates[0].y, mates[1].x, mates[1].y);
			}
		}
		std::printf("%s: %d of %d bots stuck beside teammates\n", name, stuck, walks);
		CHECK(walks > tries / 4 && stuck <= walks / 500); // 1 in 3300 of 26,506 spots, 1 in 46 without the cap
	}

	// A hurt bot that sees an enemy goes out of its sight, from random spots of the current map
	void takeCover(int tries)
	{
		Map& map = *game().map;
		std::mt19937 random(1);
		auto sees = [&](bots::V2 a, bots::V2 b)
		{ return bots::canSee(map, CVector3f(a.x, a.y, 0.25f), CVector3f(b.x, b.y, 0.25f), bots::tuning.aimRange); };
		int walks = 0, seen = 0;
		for (int i = 0; i < tries; ++i)
		{
			const bots::V2 from = spot(random, {0, 0}, 1, map.size[0] - 1.0f), enemy = spot(random, from, -8, 8);
			if (!open(from) || !open(enemy) || !sees(from, enemy))
				continue;
			++walks;
			seen += sees(walk(PLAYER_TEAM_RED, bots::DEFENDER, from, 0, &enemy), enemy);
		}
		std::printf("%d of %d hurt bots still in the enemy's sight\n", seen, walks);
		CHECK(walks > tries / 10 && seen < walks / 2); // 36%, or 82% when a bot flips between cover and fighting
	}

	// Bots stood still for up to 331 s in bot_sim matches (ROBO-338)
	void movesOn()
	{
		passTeammates("RuinDome", 3000);
		// A flag dropped against a wall: a bot goes to it, not to the tile's centre, which is out of the 0.25 return radius
		const bots::V2 flag{20.31f, 14.29f}; // 14.30 is as close as a player gets, sent in whole centimetres
		CHECK(apart(bots::navigateToward(*game().map, {20.5f, 14.5f}, flag), flag) == 0);
		passTeammates("ThunderWorld", 3000);
		takeCover(3000);
	}

	void rosterRules()
	{
		// Empty server: the target, split evenly, one slot below max always free
		bots::Teams t = bots::wanted(0, 0, 0, 8, 10);
		CHECK(t.blue == 4 && t.red == 4);
		t = bots::wanted(0, 0, 0, 12, 10);
		CHECK(t.blue + t.red == 9);
		// Each human replaces one bot, and bots fill the smaller team
		t = bots::wanted(1, 0, 1, 8, 10);
		CHECK(t.blue == 3 && t.red == 4);
		t = bots::wanted(2, 0, 2, 8, 10);
		CHECK(t.blue == 2 && t.red == 4);
		// A spectator or a connecting human replaces no bot, but takes a slot: one below max stays free
		t = bots::wanted(0, 0, 1, 8, 10);
		CHECK(t.blue + t.red == 8);
		t = bots::wanted(0, 0, 2, 8, 10);
		CHECK(t.blue + t.red == 7);
		// No bots left at the target, none with sv_bots 0
		t = bots::wanted(4, 4, 8, 8, 10);
		CHECK(t.blue + t.red == 0);
		t = bots::wanted(5, 4, 9, 8, 10); // 9 or 10 humans: still no bots, the count is the humans
		CHECK(t.blue + t.red == 0);
		t = bots::wanted(5, 5, 10, 8, 10);
		CHECK(t.blue + t.red == 0);
		t = bots::wanted(0, 0, 0, 0, 10);
		CHECK(t.blue + t.red == 0);

		CHECK(bots::name({"Servo"}, 0) == "Servo \x03[bot]"); // [bot] in cyan (^3)
		CHECK(bots::name({"Servo", "Tin Can"}, 3) == "Tin Can \x03[bot]");
		CHECK(bots::name({}, 2) == "Bot 3 \x03[bot]");
		CHECK(bots::name({std::string(40, 'x')}, 0) == std::string(24, 'x') + " \x03[bot]"); // fits playerName[32]
		CHECK(bots::name({std::string(40, 'x')}, 0).size() == 31);
		CHECK(std::string(textColorLess(bots::name({"Servo"}, 0).c_str()).s) == "Servo [bot]"); // matching by name strips the colour
		const std::vector<std::string> three = {"Servo", "Tin Can", "Bolt"};
		CHECK(bots::pickName(three, {}, 0) == 0 && bots::pickName(three, {}, 5) == 2); // the roll picks among free names
		CHECK(bots::pickName(three, {bots::name(three, 0)}, 0) == 1); // a taken name is skipped
		CHECK(bots::pickName(three, {bots::name(three, 0), bots::name(three, 2)}, 7) == 1);
		CHECK(bots::pickName(three, {bots::name(three, 0), bots::name(three, 1), bots::name(three, 2)}, 0) == -1);
		CHECK(bots::pickName({}, {}, 3) == -1);
		const char* path = "bots-test-names.txt";
		std::ofstream(path) << "# comment\nServo\r\n\nTin Can \n";
		const std::vector<std::string> names = bots::loadNames(path);
		CHECK(names.size() == 2 && names[0] == "Servo" && names[1] == "Tin Can");
		std::remove(path);
		CHECK(bots::loadNames("no-such-file.txt").empty());
	}

	// ROBO-347: about a quarter of a CTF team defends. With a third, 2 of 4 defended and Rig matches often scored no capture.
	void naturalDefenders()
	{
		CHECK(bots::naturalDefenders(1) == 0);
		CHECK(bots::naturalDefenders(2) == 1 && bots::naturalDefenders(3) == 1);
		CHECK(bots::naturalDefenders(4) == 1 && bots::naturalDefenders(5) == 1);
		CHECK(bots::naturalDefenders(6) == 2 && bots::naturalDefenders(9) == 2);
		CHECK(bots::naturalDefenders(10) == 3 && bots::naturalDefenders(16) == 3);
	}

	// Two seconds of a blue bot standing at `me` with a red player at `enemy`: does it fire a shot?
	bool shoots(const bots::V2& me, const bots::V2& enemy)
	{
		bots::World w = bots::buildWorld(game());
		for (int i = 0; i < MAX_PLAYER; ++i)
			w.alive[i] = i < 2;
		w.team[0] = PLAYER_TEAM_BLUE, w.team[1] = PLAYER_TEAM_RED;
		w.pos[0] = CVector3f(me.x, me.y, 0), w.pos[1] = CVector3f(enemy.x, enemy.y, 0);
		game().players[0]->mfElapsedSinceLastShot = 100; // think() doesn't advance it: a shot just before would block all of them
		bots::Brain brain;
		for (int t = 0; t < 60; ++t)
			if (bots::think(brain, w, 0, w.pos[0], *game().players[0], 1 / 30.0f).fire != bots::Action::NONE)
				return true;
		return false;
	}

	// ROBO-212: with friendly fire on in a team mode, bots don't hit their own team
	void holdsForTeammate()
	{
		bots::World w;
		w.gameType = GAME_TYPE_CTF;
		for (int i = 0; i < 3; ++i)
			w.alive[i] = true;
		w.team[0] = w.team[1] = PLAYER_TEAM_BLUE; // slot 0 shoots, slot 1 is its teammate
		w.team[2] = PLAYER_TEAM_RED;
		const CVector3f me(2, 5, 0), enemy(8, 5, 0), between(5, 5, 0), aside(5, 8, 0), behind(10, 5, 0);
		w.pos[0] = me, w.pos[2] = enemy;
		const bool savedFriendlyFire = gameVar.sv_friendlyFire;
		gameVar.sv_friendlyFire = true;
		w.pos[1] = between;
		CHECK(bots::holdsForTeammate(w, 0, me, enemy, WEAPON_SMG));
		w.pos[1] = aside;
		CHECK(!bots::holdsForTeammate(w, 0, me, enemy, WEAPON_SMG));
		CHECK(bots::holdsForTeammate(w, 0, me, enemy, WEAPON_GRENADE) && bots::holdsForTeammate(w, 0, me, enemy, WEAPON_COCKTAIL_MOLOTOV));
		w.pos[1] = CVector3f(5, 5.4f, 0); // clear of the centre line, on a barrel's line
		CHECK(!bots::holdsForTeammate(w, 0, me, enemy, WEAPON_SMG));
		CHECK(bots::holdsForTeammate(w, 0, me, enemy, WEAPON_DUAL_MACHINE_GUN));
		w.pos[1] = behind;
		CHECK(!bots::holdsForTeammate(w, 0, me, enemy, WEAPON_SMG)); // behind the target: the bullet stops at it
		CHECK(bots::holdsForTeammate(w, 0, me, enemy, WEAPON_PHOTON_RIFLE)); // the beam goes through
		CHECK(bots::holdsForTeammate(w, 0, me, enemy, WEAPON_BAZOOKA)); // within 3 of the blast
		w.alive[1] = false;
		CHECK(!bots::holdsForTeammate(w, 0, me, enemy, WEAPON_PHOTON_RIFLE)); // a dead teammate blocks nothing
		w.alive[1] = true;
		w.pos[1] = between;
		w.gameType = GAME_TYPE_DM; // no teams
		CHECK(!bots::holdsForTeammate(w, 0, me, enemy, WEAPON_SMG) && !bots::holdsForTeammate(w, 0, me, enemy, WEAPON_GRENADE));
		w.gameType = GAME_TYPE_CTF;
		gameVar.sv_friendlyFire = false;
		CHECK(!bots::holdsForTeammate(w, 0, me, enemy, WEAPON_SMG) && !bots::holdsForTeammate(w, 0, me, enemy, WEAPON_GRENADE));
		gameVar.sv_friendlyFire = savedFriendlyFire;
	}
}

int main(int, char** argv)
{
	rosterRules();
	naturalDefenders();
	holdsForTeammate();
	if (!harness::start(argv[0]))
	{
		std::printf("FAIL: server did not start\n");
		return 1;
	}

	// The shipped names file loads
	CHECK(server().botNames.size() == 18);

	// sv_bots 8 on an empty CTF server (sv_maxPlayer 10): 4 bots per team, shown as players
	console->sendCommand("set sv_bots 8");
	harness::tick(2);
	CHECK(botsOn(PLAYER_TEAM_BLUE) == 4 && botsOn(PLAYER_TEAM_RED) == 4);
	CHECK(game().countPlayers().bots == 8 && game().countPlayers().total() == 8);
	std::vector<std::string> botNames; // each from the list, none twice
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (Player* p = game().players[i])
		{
			const std::string name = p->name.s;
			CHECK(name.size() > 7 && name.substr(name.size() - 7) == " \x03[bot]");
			CHECK(p->ping == 0);
			bool listed = false;
			for (int n = 0; n < (int)server().botNames.size(); ++n)
				listed = listed || name == bots::name(server().botNames, n);
			CHECK(listed);
			CHECK(std::find(botNames.begin(), botNames.end(), name) == botNames.end());
			botNames.push_back(name);
		}

	// They spawn after the respawn delay and move, shoot, and are never kicked by the join timeout or the anti-cheat.
	// A bot that spawned may already be dead again (the shipped CTF script plays Pro damage, ADR 0052).
	CVector3f start[MAX_PLAYER];
	harness::tick(30 * 7);
	int alive = 0, spawned = 0;
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (Player* p = game().players[i])
		{
			alive += p->status == PLAYER_STATUS_ALIVE;
			spawned += p->status == PLAYER_STATUS_ALIVE || p->deaths > 0;
			start[i] = p->currentCF.position;
		}
	CHECK(spawned == 8);
	harness::tick(30 * 30);
	int moved = 0;
	unsigned shots = 0;
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (Player* p = game().players[i])
		{
			moved += distance(start[i], p->currentCF.position) > 0.5f;
			if (server().bots[i])
				shots += server().bots[i]->brain.shotsFired;
		}
	CHECK(game().countPlayers().bots == 8);
	CHECK(moved >= 4);
	CHECK(shots > 0);
	std::printf("bots: %d alive, %d moved, %u shots\n", alive, moved, shots);

	// Nothing is sent to a bot's babonetID: bots have no connection
	int toBots = 0;
	for (const harness::SentPacket& p : harness::sent())
		if ((UINT4)p.destination >= Server::BOT_BABONET_ID)
			++toBots;
	CHECK(toBots == 0);

	// ROBO-191: a kicked or banned bot leaves no ban row: it has no IP and comes straight back
	const size_t bans = server().bans.entries().size();
	console->sendCommand("kickid 0");
	console->sendCommand("banid 1");
	harness::tick(2);
	CHECK(server().bans.entries().size() == bans && botsOn(PLAYER_TEAM_BLUE) == 4 && botsOn(PLAYER_TEAM_RED) == 4);

	// A flag carrier is the last bot of its team to leave, though the newest one alive goes first
	int carrier = -1, blueAlive = 0;
	for (int frame = 0; frame < 30 * 60 && blueAlive < 2; ++frame)
	{
		harness::tick(1);
		blueAlive = 0;
		for (int i = 0; i < MAX_PLAYER; ++i)
			if (game().players[i] && game().players[i]->teamID == PLAYER_TEAM_BLUE && game().players[i]->status == PLAYER_STATUS_ALIVE)
				++blueAlive, carrier = i;
	}
	CHECK(blueAlive >= 2);
	const Player* carrying = carrier >= 0 ? game().players[carrier] : 0;
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (game().players[i])
			game().players[i]->timeAlive = i == carrier ? 0.0f : 100.0f;
	const int redFlag = game().map->flagState[1];
	game().map->flagState[1] = carrier;
	console->sendCommand("set sv_bots 2");
	server().updateBots(0);
	CHECK(botsOn(PLAYER_TEAM_BLUE) == 1 && carrier >= 0 && game().players[carrier] == carrying);
	game().map->flagState[1] = redFlag;
	console->sendCommand("set sv_bots 8");
	harness::tick(2);

	// A human joins blue: one blue bot leaves, the count stays 8 (8/10 in the browser)
	UINT4 human = harness::spawned(WEAPON_SMG);
	harness::tick(2);
	CHECK(botsOn(PLAYER_TEAM_BLUE) == 3 && botsOn(PLAYER_TEAM_RED) == 4);
	CHECK(game().countPlayers().humans == 1 && game().countPlayers().total() == 8);
	// The human's team chat and a name change go to its team, not to the bots' network ids
	harness::sent().clear();
	net_clsv_svcl_chat chat = {};
	chat.teamID = PLAYER_TEAM_BLUE;
	std::snprintf(chat.message, sizeof(chat.message), "Tester: go");
	harness::deliver(human, NET_CLSV_SVCL_CHAT, chat);
	net_clsv_svcl_player_change_name rename = {};
	rename.playerID = (int8_t)harness::slotOf(human);
	std::snprintf(rename.playerName, sizeof(rename.playerName), "Renamed");
	harness::deliver(human, NET_CLSV_SVCL_PLAYER_CHANGE_NAME, rename);
	harness::tick(2);
	int chats = 0, toBotsLater = 0;
	for (const harness::SentPacket & p : harness::sent())
	{
		chats += p.typeID == NET_CLSV_SVCL_CHAT || p.typeID == NET_CLSV_SVCL_PLAYER_CHANGE_NAME;
		toBotsLater += (UINT4)p.destination >= Server::BOT_BABONET_ID;
	}
	CHECK(chats >= 1 && toBotsLater == 0);

	// The human leaves: the bot comes back
	harness::disconnect(human);
	harness::tick(2);
	CHECK(botsOn(PLAYER_TEAM_BLUE) == 4 && game().countPlayers().total() == 8);

	// Bots are never written to stats or accounts: those need a logged-in user id
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (Player* p = game().players[i])
			CHECK(p->userID == 0);

	movesOn();

	// A new map keeps the random sequence: seeding from the clock there made bot_sim differ from run to run (ROBO-338)
	game().random.seed(1);
	game().createMap();
	const int first = game().random.below(1 << 30);
	game().random.seed(2);
	game().createMap();
	CHECK(game().random.below(1 << 30) != first);

	// Bots stay through a map change, and play deathmatch (the server rebalances them into one team)
	console->sendCommand("set sv_gameType 0");
	console->sendCommand("changemap DirtyTroll");
	harness::tick(30 * 20);
	CHECK(game().gameType == GAME_TYPE_DM);
	CHECK(game().countPlayers().bots == 8);
	// Two equally short routes around DirtyTroll's west block (x 2-4, y 9-11): the last waypoint's side wins, so a
	// goal that moves a little doesn't swap them every frame (ROBO-332)
	CHECK(game().map && game().map->mapName == "DirtyTroll");
	const bots::V2 from{3.5f, 12.5f}, to{3.5f, 8.5f}, west{2.5f, 12.5f}, east{4.5f, 12.5f};
	CHECK(bots::navigateToward(*game().map, from, to, &west).x == west.x);
	CHECK(bots::navigateToward(*game().map, from, to, &east).x == east.x);
	CHECK(shoots(west, east)); // in the open
	CHECK(!shoots(from, to)); // ROBO-191: never at an enemy behind the block
	unsigned before = 0, after = 0;
	int mostAlive = 0; // deathmatch on a small arena kills fast: respawning keeps most of them up at some point
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (server().bots[i])
			before += server().bots[i]->brain.shotsFired;
	for (int second = 0; second < 20; ++second)
	{
		harness::tick(30);
		int aliveNow = 0;
		for (int i = 0; i < MAX_PLAYER; ++i)
			if (server().bots[i])
				aliveNow += game().players[i]->status == PLAYER_STATUS_ALIVE;
		if (aliveNow > mostAlive)
			mostAlive = aliveNow;
	}
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (server().bots[i])
			after += server().bots[i]->brain.shotsFired;
	std::printf("deathmatch: up to %d alive, %u shots\n", mostAlive, after - before);
	CHECK(mostAlive >= 4 && after > before);

	// An admin moves everyone to spectator: the bots ask to rejoin their teams, and no extra bots fill slots
	console->sendCommand("allwatch");
	harness::tick(3);
	CHECK(game().countPlayers().bots == 8);
	harness::tick(30 * 2);
	CHECK(botsOn(PLAYER_TEAM_BLUE) == 4 && botsOn(PLAYER_TEAM_RED) == 4 && game().countPlayers().bots == 8);

	// sv_bots changes take effect at once
	console->sendCommand("set sv_bots 4");
	harness::tick(1);
	CHECK(game().countPlayers().bots == 4);
	// A kick vote on a bot ends when that bot leaves (ROBO-108), so it can't kick the slot's next player
	net_clsv_svcl_vote_request vote = {};
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (game().players[i])
			std::snprintf(vote.vote, sizeof(vote.vote), "kickid %d", i);
	game().voting.castVote(&game(), vote);
	game().voting.activePlayersID.assign(3, 0); // three humans still to vote
	harness::tick(1);
	CHECK(game().voting.votingInProgress);
	console->sendCommand("set sv_bots 0");
	harness::tick(1);
	CHECK(game().countPlayers().bots == 0 && game().countPlayers().total() == 0);
	CHECK(!game().voting.votingInProgress);

	harness::stop();
	return harness::failures();
}
