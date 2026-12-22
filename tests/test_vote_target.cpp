// A kick or ban vote ends as failed when its target leaves, whichever way the slot is freed, so it can't hit the
// slot's next player (ROBO-108).
#include "server_harness.h"

#include "Console.h"
#include "Game.h"
#include "Scene.h"
#include "Server.h"

#include <cstdio>
#include <cstdlib>
#include <string>

extern Scene* scene;

namespace
{
	const int BLUE = 0, RED = 1;

	Game& game()
	{
		return *scene->server->game;
	}

	UINT4 player(const char* name, int team)
	{
		UINT4 id = harness::join();
		net_clsv_svcl_player_change_name rename = {};
		rename.playerID = (int8_t)harness::slotOf(id);
		std::snprintf(rename.playerName, sizeof(rename.playerName), "%s", name);
		harness::deliver(id, NET_CLSV_SVCL_PLAYER_CHANGE_NAME, rename);
		net_clsv_svcl_team_request request = {};
		request.playerID = (int8_t)harness::slotOf(id);
		request.teamRequested = (int8_t)team;
		harness::deliver(id, NET_CLSV_SVCL_TEAM_REQUEST, request);
		return id;
	}

	void callVote(UINT4 from, const std::string& command)
	{
		net_clsv_svcl_vote_request request = {};
		request.playerID = (int8_t)harness::slotOf(from);
		std::snprintf(request.vote, sizeof(request.vote), "%s", command.c_str());
		harness::deliver(from, NET_CLSV_SVCL_VOTE_REQUEST, request);
	}

	void voteYes(UINT4 from)
	{
		net_clsv_vote vote = {};
		vote.playerID = (int8_t)harness::slotOf(from);
		vote.value = true;
		harness::deliver(from, NET_CLSV_VOTE, vote);
	}

	int results(bool passed)
	{
		int n = 0;
		for (const harness::SentPacket& p : harness::sent())
			n += p.typeID == NET_SVCL_VOTE_RESULT && ((const net_svcl_vote_result*)p.data.data())->passed == passed;
		return n;
	}

	enum Leave
	{
		DISCONNECTS,
		KICKED_BY_ADMIN
	};

	// Two voters and a target. The target leaves mid-vote and a newcomer takes its slot; both voters then vote yes.
	void targetLeaves(const char* command, bool byID, Leave leave)
	{
		std::printf("vote %s, target %s\n", command, leave == DISCONNECTS ? "disconnects" : "is kicked by an admin");
		const UINT4 a = player("Alpha", BLUE), b = player("Bravo", RED), target = player("Target", BLUE);
		const int slot = harness::slotOf(target);
		CHECK(slot >= 0);
		harness::sent().clear();
		callVote(a, std::string(command) + " " + (byID ? std::to_string(slot) : "Target"));
		CHECK(game().voting.votingInProgress);

		if (leave == DISCONNECTS)
			harness::disconnect(target);
		else
			console->sendCommand(CString("kickid %d", slot));
		harness::tick();
		CHECK(harness::slotOf(target) == -1);
		CHECK(!game().voting.votingInProgress);
		CHECK(results(false) == 1);

		const UINT4 newcomer = player("Target", BLUE);
		CHECK(harness::slotOf(newcomer) == slot);
		voteYes(a);
		voteYes(b);
		harness::tick(2);
		CHECK(harness::slotOf(newcomer) == slot);
		CHECK(results(true) == 0);

		for (UINT4 id : {a, b, newcomer})
			harness::disconnect(id);
		harness::tick(4);
	}

	// Someone else leaving doesn't end the vote, and a passed vote still kicks its target
	void otherLeaves()
	{
		const UINT4 a = player("Alpha", BLUE), b = player("Bravo", RED), target = player("Target", BLUE), other = player("Other", RED);
		harness::sent().clear();
		callVote(a, "kickid " + std::to_string(harness::slotOf(target)));
		harness::disconnect(other);
		harness::tick();
		CHECK(game().voting.votingInProgress && results(false) == 0);
		voteYes(a);
		voteYes(b);
		voteYes(target);
		harness::tick(2);
		CHECK(harness::slotOf(target) == -1);
		CHECK(results(true) == 1 && results(false) == 0);
		harness::disconnect(a);
		harness::disconnect(b);
		harness::tick(3);
	}
}

int main(int, char** argv)
{
	const char* pref = std::getenv("BV2_PREF_DIR");
	std::remove((std::string(pref ? pref : ".") + "/banlist.tsv").c_str()); // a failed run leaves the clients' IP banned
	if (!harness::start(argv[0]))
		return 1;
	console->sendCommand("set sv_bots 0");
	for (const char* command : {"kick", "ban", "kickid", "banid"})
		console->sendCommand(CString("voteon %s", command));
	for (Leave leave : {DISCONNECTS, KICKED_BY_ADMIN})
	{
		targetLeaves("kick", false, leave);
		targetLeaves("ban", false, leave);
		targetLeaves("kickid", true, leave);
		targetLeaves("banid", true, leave);
	}
	otherLeaves();
	harness::stop();
	if (harness::failures() == 0)
		std::printf("ok: vote target\n");
	return harness::failures() ? 1 : 0;
}
