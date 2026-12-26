// ROBO-413: how close to a ball's centre a shot must pass is a server variable per gun, and bots fire the dual machine
// gun from both sides of the ball.
#include "server_harness.h"

#include "Console.h"
#include "Game.h"
#include "GameVar.h"
#include "Map.h"
#include "Scene.h"
#include "Server.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

extern Scene* scene;

namespace
{
	const float FULL = 10;

	Game& game()
	{
		return *scene->server->game;
	}

	void place(Player* p, const CVector3f& at)
	{
		for (CoordFrame* cf : {&p->currentCF, &p->lastCF, &p->netCF0, &p->netCF1})
		{
			cf->position = at;
			cf->vel = CVector3f(0, 0, 0);
		}
		p->immuneTime = p->protection = 0;
		p->life = FULL; // far more than any shot takes: a dead target would end the test
	}

	// A spot with 4 open units to its right and 1 around that line
	CVector3f openSpot()
	{
		const Map& map = *game().map;
		for (int y = 2; y < map.size[1] - 2; ++y)
			for (int x = 2; x < map.size[0] - 7; ++x)
			{
				bool open = true;
				for (int j = -1; j <= 1; ++j)
					for (int i = -1; i <= 5; ++i)
						open = open && map.cells[(y + j) * map.size[0] + x + i].passable;
				if (open)
					return CVector3f(x + .5f, y + .5f, .25f);
			}
		CHECK(!"the map has an open spot");
		return CVector3f(2, 2, .25f);
	}

	// The harness client never answers pings: answer for it, or the server drops it after 3 seconds
	void tickAlive(int frames)
	{
		for (int t = 0; t < frames; ++t)
		{
			for (int i = 0; i < MAX_PLAYER; ++i)
				if (Player* p = game().players[i])
					p->waitForPong = false, p->currentPingFrame = 0, p->ping = 0;
			harness::tick();
		}
	}

	struct Range
	{
		Player *shooter, *target;
		CVector3f spot;

		// Fires `weaponID` without spread along +x at a ball `ahead` units away, `beside` off the line; returns the damage
		// done at once, and after a second of frames for the photon rifle's beam
		float shoot(int weaponID, float beside, float ahead = 3, bool beam = false)
		{
			shooter->switchWeapon(weaponID, true);
			shooter->weapon->impressision = 0;
			shooter->weapon->currentImp = 0;
			shooter->incShot = 0;
			place(shooter, spot);
			place(target, spot + CVector3f(ahead, beside, 0));
			net_clsv_player_shoot shot = {};
			shot.playerID = (int8_t)shooter->playerID;
			shot.weaponID = (int8_t)weaponID;
			for (int a = 0; a < 3; ++a)
				shot.p1[a] = (int16_t)std::lround(spot[a] * 100);
			shot.p2[0] = 100;
			game().shootSV(shot);
			if (beam)
				tickAlive(30);
			const float done = FULL - target->life;
			shooter->incShot = 0;
			return done;
		}
	};

	// ROBO-419: a new player's flamethrower range must not depend on what its memory held before
	void newPlayerHasNotFired()
	{
		alignas(Player) static unsigned char memory[sizeof(Player)];
		for (volatile unsigned char& byte : memory) // volatile: the compiler may drop a plain fill before the constructor
			byte = 0x42;
		Player* p = new (memory) Player(MAX_PLAYER - 1, game().map, &game());
		CHECK(p->secondsFired == 0);
		p->~Player();
	}

	void hitRadii(Range& range)
	{
		struct Gun
		{
			int weaponID;
			float radius;
			float* variable;
		};
		const Gun guns[] = {
			{WEAPON_SMG, .20f, &gameVar.sv_smgHitRadius},
			{WEAPON_SNIPER, .17f, &gameVar.sv_sniperHitRadius},
			{WEAPON_DUAL_MACHINE_GUN, .25f, &gameVar.sv_dmgHitRadius},
			{WEAPON_CHAIN_GUN, .20f, &gameVar.sv_cgHitRadius},
			{WEAPON_PHOTON_RIFLE, .20f, &gameVar.sv_photonHitRadius},
		};
		for (const Gun& gun : guns)
		{
			CHECK(*gun.variable == gun.radius);
			const bool in = range.shoot(gun.weaponID, gun.radius - .02f) > 0, out = range.shoot(gun.weaponID, gun.radius + .02f) > 0;
			if (!in || out)
				std::printf("weapon %d: hits inside its radius %d, outside %d\n", gun.weaponID, in, out);
			CHECK(in);
			CHECK(!out);
			*gun.variable = .4f;
			CHECK(range.shoot(gun.weaponID, .38f) > 0); // the server variable decides, nothing else
			*gun.variable = gun.radius;
		}

		// The shotgun's pellets keep their spread: count hits over many blasts
		CHECK(gameVar.sv_shottyHitRadius == .22f);
		int narrow = 0, wide = 0;
		for (int i = 0; i < 200; ++i)
		{
			gameVar.sv_shottyHitRadius = .05f;
			narrow += range.shoot(WEAPON_SHOTGUN, .2f, 1.5f) > 0;
			gameVar.sv_shottyHitRadius = .5f;
			wide += range.shoot(WEAPON_SHOTGUN, .2f, 1.5f) > 0;
		}
		gameVar.sv_shottyHitRadius = .22f;
		std::printf("shotgun blasts that hit: %d of 200 at 0.05, %d at 0.5\n", narrow, wide);
		CHECK(wide == 200 && narrow < 200);

		// The photon rifle's lingering beam is wider than its first hit
		CHECK(gameVar.sv_photonBeamHitRadius == .30f);
		CHECK(range.shoot(WEAPON_PHOTON_RIFLE, .27f) == 0);
		CHECK(range.shoot(WEAPON_PHOTON_RIFLE, .27f, 3, true) > 0);
		CHECK(range.shoot(WEAPON_PHOTON_RIFLE, .33f, 3, true) == 0);

		// The flamethrower keeps its own width
		CHECK(range.shoot(WEAPON_FLAME_THROWER, .45f, 2) > 0);
	}

	// Bots hold dual machine guns until shots from both barrels were seen
	void botBarrels()
	{
		console->sendCommand("set sv_bots 6");
		int left = 0, right = 0, centre = 0, wrongMarker = 0;
		for (int t = 0; t < 30 * 180 && (left < 5 || right < 5); ++t)
		{
			for (int i = 0; i < MAX_PLAYER; ++i)
			{
				Player* p = game().players[i];
				if (p && p->isBot && p->status == PLAYER_STATUS_ALIVE && p->weapon && p->weapon->weaponID != WEAPON_DUAL_MACHINE_GUN)
					p->switchWeapon(WEAPON_DUAL_MACHINE_GUN, true);
			}
			harness::sent().clear();
			harness::tick();
			for (const harness::SentPacket& packet : harness::sent())
			{
				if (packet.typeID != NET_SVCL_PLAYER_SHOOT)
					continue;
				net_svcl_player_shoot shot;
				std::memcpy(&shot, packet.data.data(), sizeof(shot));
				const Player* p = game().players[(int)shot.playerID];
				if (!p || !p->isBot || shot.weaponID != WEAPON_DUAL_MACHINE_GUN || p->status != PLAYER_STATUS_ALIVE)
					continue;
				const float ox = shot.p1[0] / 100.0f - p->currentCF.position[0], oy = shot.p1[1] / 100.0f - p->currentCF.position[1];
				const float dx = (shot.p2[0] - shot.p1[0]) / 100.0f, dy = (shot.p2[1] - shot.p1[1]) / 100.0f, len = std::sqrt(dx * dx + dy * dy);
				if (len < 1)
					continue; // too short to tell a side
				const float side = (ox * dy - oy * dx) / len;
				wrongMarker += std::fabs(side) > .1f && shot.nuzzleID != (side > 0 ? 0 : 1); // marker 0 is on the right
				(side > .1f ? right : side < -.1f ? left
												  : centre)++;
			}
		}
		std::printf("bot dual machine gun shots: %d left, %d right, %d centre\n", left, right, centre);
		CHECK(left >= 5 && right >= 5);
		CHECK(wrongMarker == 0);
		CHECK(centre <= (left + right) / 10); // a barrel against a wall starts at the wall
	}
}

int main(int, char** argv)
{
	if (!harness::start(argv[0], "TDM"))
		return 1;
	console->sendCommand("set sv_bots 0");
	harness::tick(30);
	const UINT4 a = harness::spawned(WEAPON_SMG), b = harness::spawned(WEAPON_SMG);
	Range range = {game().players[harness::slotOf(a)], game().players[harness::slotOf(b)], openSpot()};
	range.target->teamID = PLAYER_TEAM_RED;
	newPlayerHasNotFired();
	hitRadii(range);
	botBarrels();
	harness::stop();
	return harness::failures() ? 1 : 0;
}
