#pragma once
// The rules that differ between game modes (ROBO-373). A new mode is a class and a line in gameMode()'s table; other
// code asks the mode, never for a GAME_TYPE_*.

#include "CVector.h"

class Game;
class Map;
class Player;
class Server;
namespace bots
{
	struct World;
	struct V2;
}

class GameMode
{
public:
	GameMode(const char* reportName, const char* title, const char* description) : reportName(reportName), title(title), description(description) {}
	virtual ~GameMode() = default;

	const char* const reportName; // the match report's <gamemode>
	const char* const title; // lang_* keys, "" for none
	const char* const description;

	virtual bool teams() const { return false; } // blue plays red; otherwise everyone plays everyone
	virtual bool flags() const { return false; } // flags to capture: pods, flag state, the bots' goals
	virtual bool roundClock() const { return false; } // the HUD shows the round's time instead of the leader
	virtual bool hosted() const { return true; } // the host page offers the mode
	virtual bool hostsTeamRules() const { return teams(); } // the host page offers the team rules
	virtual const char* scoreLabel() const { return "lang_host_playerScoreLimit"; } // the host page's limit field
	bool canHurt(int teamA, int teamB) const { return !teams() || teamA != teamB; }

	// The team score that the HUD and scoreboard show, and what it takes to win (0: no limit)
	virtual int teamScore(const Game& game, int team) const;
	virtual int scoreLimit() const;

	// Win rule: GAME_PLAYING, or how the match ended
	virtual int result(const Game& game) const = 0;

	// Score rule, on the server and on each client: a teammate or oneself on a team, or anyone else
	virtual void teamKill(Game& game, Player& killer) const;
	virtual void kill(Game& game, Player& killer, Player& victim) const;

	// Spawn rule: false when the map has no place
	virtual bool spawnPosition(Game& game, Player& player, CVector3f& position) const;
	virtual bool mapValid(const Map& map) const;

	// Where the bot in `slot` heads when it isn't fighting or retreating; false: it hunts the nearest enemy. A mode with
	// flags() gets the flag goals in Bot.cpp instead
	virtual bool botGoal(const bots::World& /*world*/, int /*slot*/, bots::V2& /*goal*/) const { return false; }

	virtual void update(Server& /*server*/, float /*delay*/) const {} // the server's own tick; a map is loaded
};

const GameMode& gameMode(int gameType);
int gameModeCount(); // the modes of the table: sv_gameType is 0 to this - 1
