#include "GameMode.h"
#include "Game.h"
#include "GameVar.h"
#include "Server.h"

namespace
{
	void addTeamScore(Game& game, int team, int points)
	{
		if (team == PLAYER_TEAM_BLUE)
			game.blueScore += points;
		else if (team == PLAYER_TEAM_RED)
			game.redScore += points;
	}

	bool timeIsUp(const Game& game)
	{
		return game.gameTimeLeft == 0 && gameVar.sv_gameTimeLimit > 0;
	}

	int winner(int blue, int red)
	{
		return blue == red ? GAME_DRAW : blue > red ? GAME_BLUE_WIN
													: GAME_RED_WIN;
	}

	// Blue is asked first: both over the limit with different scores is a blue win
	int limitReached(int blue, int red, int limit)
	{
		if (limit <= 0 || (blue < limit && red < limit))
			return GAME_PLAYING;
		return blue == red ? GAME_DRAW : blue >= limit ? GAME_BLUE_WIN
													   : GAME_RED_WIN;
	}

	int roundsResult(const Game& game)
	{
		return timeIsUp(game) ? winner(game.blueWin, game.redWin) : limitReached(game.blueWin, game.redWin, gameVar.sv_winLimit);
	}

	class Deathmatch : public GameMode
	{
	public:
		Deathmatch() : GameMode("DM", "lang_welcome_freeForAll", "lang_deathmatchD") {}

		int result(const Game& game) const override
		{
			if (timeIsUp(game))
				return GAME_DONT_SHOW;
			for (int i = 0; i < MAX_PLAYER; ++i)
				if (const Player* player = game.players[i]; player && player->score >= gameVar.sv_scoreLimit && gameVar.sv_scoreLimit > 0)
					return GAME_DONT_SHOW;
			return GAME_PLAYING;
		}
	};

	class TeamDeathmatch : public GameMode
	{
	public:
		TeamDeathmatch() : GameMode("TDM", "lang_welcome_teamDeathmatch", "lang_teamDeathmatchD") {}
		bool teams() const override { return true; }
		const char* scoreLabel() const override { return "lang_host_teamScoreLimit"; }

		int result(const Game& game) const override
		{
			return timeIsUp(game) ? GAME_DONT_SHOW : limitReached(game.blueScore, game.redScore, gameVar.sv_scoreLimit);
		}

		void teamKill(Game& game, Player& killer) const override
		{
			addTeamScore(game, killer.teamID, -1);
			GameMode::teamKill(game, killer);
		}
	};

	class CaptureTheFlag : public GameMode
	{
	public:
		CaptureTheFlag() : GameMode("CTF", "lang_welcome_captureTheFlag", "lang_captureTheFlagD") {}
		bool teams() const override { return true; }
		bool flags() const override { return true; }
		const char* scoreLabel() const override { return "lang_host_captureLimit"; }

		int teamScore(const Game& game, int team) const override { return team == PLAYER_TEAM_RED ? game.redWin : game.blueWin; }
		int scoreLimit() const override { return gameVar.sv_winLimit; }
		int result(const Game& game) const override { return roundsResult(game); }

		// Only captures score
		void teamKill(Game& game, Player& killer) const override { killer.deaths++; }
		void kill(Game& game, Player& killer, Player& victim) const override
		{
			if (&killer != &victim)
				killer.kills++;
			victim.deaths++;
		}

		bool spawnPosition(Game& game, Player& player, CVector3f& position) const override
		{
			if (!GameMode::spawnPosition(game, player, position))
				return false;
			if (game.spawnType == SPAWN_TYPE_LADDER && gameVar.sv_gameTimeLimit - game.gameTimeLeft < 10.0f)
				position = game.map->flagPodPos[player.teamID];
			return true;
		}

		bool mapValid(const Map& map) const override
		{
			const CVector3f unset(0, 0, 0);
			return GameMode::mapValid(map) && map.flagPodPos[0] != unset && map.flagPodPos[1] != unset;
		}

		void update(Server& server, float delay) const override { server.updateCTF(delay); }
	};

	class Champion : public GameMode
	{
	public:
		Champion() : GameMode("SND", "lang_browser_champion", "") {}
		bool hosted() const override { return false; } // ROBO-263
		bool roundClock() const override { return true; }
		bool hostsTeamRules() const override { return true; }
		int result(const Game& game) const override { return roundsResult(game); }

		// Every player has a slot of 5 spawn points for the round
		bool spawnPosition(Game& game, Player& player, CVector3f& position) const override
		{
			const std::vector<CVector3f>& spawns = game.map->dm_spawns;
			if (spawns.empty())
				return false;
			int slot = player.spawnSlot;
			if (slot == -1)
			{
				slot = 0;
				for (int i = 0; i < MAX_PLAYER; ++i)
					if (slotFree(game, player, i))
					{
						slot = player.spawnSlot = i;
						break;
					}
			}
			const int size = 5;
			unsigned int point = slot * size + game.random.below(size);
			if (point >= spawns.size()) // R13: was >, which let index == size through
				point = (int)spawns.size() - 1;
			position = CVector3f(spawns[point][0], spawns[point][1], .25f);
			return true;
		}

		void update(Server& server, float delay) const override { server.updateSnD(delay); }

	private:
		static bool slotFree(const Game& game, const Player& player, int slot)
		{
			for (int i = 0; i < MAX_PLAYER; ++i)
				if (const Player* other = game.players[i]; other && other != &player && other->spawnSlot == slot && (other->teamID == PLAYER_TEAM_BLUE || other->teamID == PLAYER_TEAM_RED))
					return false;
			return true;
		}
	};
}

int GameMode::teamScore(const Game& game, int team) const
{
	return team == PLAYER_TEAM_RED ? game.redScore : game.blueScore;
}

int GameMode::scoreLimit() const
{
	return gameVar.sv_scoreLimit;
}

void GameMode::teamKill(Game& game, Player& killer) const
{
	killer.deaths++;
	killer.score--;
}

void GameMode::kill(Game& game, Player& killer, Player& victim) const
{
	victim.deaths++;
	if (&killer == &victim)
	{
		killer.kills--;
		killer.score--;
		return;
	}
	addTeamScore(game, killer.teamID, 1);
	killer.kills++;
	killer.score++;
}

// The spawn point farthest from the nearest live opponent, or any when there is none
bool GameMode::spawnPosition(Game& game, Player& player, CVector3f& position) const
{
	const std::vector<CVector3f>& spawns = game.map->dm_spawns;
	if (spawns.empty())
		return false;
	float currentScore = 0;
	int bestFound = 0;
	for (int i = 0; i < (int)spawns.size(); ++i)
	{
		float nearestPlayer = 100000;
		int nbPlayer = 0;
		for (int j = 0; j < MAX_PLAYER; ++j)
		{
			const Player* other = game.players[j];
			if (other && other != &player && canHurt(other->teamID, player.teamID) && other->status == PLAYER_STATUS_ALIVE)
			{
				nbPlayer++;
				float dis = distanceSquared(spawns[i], other->currentCF.position);
				if (dis < nearestPlayer)
					nearestPlayer = dis;
			}
		}
		if (nearestPlayer > currentScore)
		{
			currentScore = nearestPlayer;
			bestFound = i;
		}
		if (nbPlayer == 0)
		{
			bestFound = game.random.below((int)spawns.size());
			break;
		}
	}
	position = CVector3f(spawns[bestFound][0], spawns[bestFound][1], .25f);
	return true;
}

bool GameMode::mapValid(const Map& map) const
{
	return !map.dm_spawns.empty();
}

namespace
{
	// In sv_gameType order
	const std::vector<const GameMode*>& modeTable()
	{
		static const Deathmatch deathmatch;
		static const TeamDeathmatch teamDeathmatch;
		static const CaptureTheFlag captureTheFlag;
		static const Champion champion;
		static const std::vector<const GameMode*> modes = {&deathmatch, &teamDeathmatch, &captureTheFlag, &champion};
		return modes;
	}
}

int gameModeCount()
{
	return (int)modeTable().size();
}

const GameMode& gameMode(int gameType)
{
	// A server's packet can hold any number. An unknown mode is a team mode: teammates aren't hit, no flags to draw
	return *modeTable()[gameType >= 0 && gameType < gameModeCount() ? gameType : GAME_TYPE_TDM];
}
