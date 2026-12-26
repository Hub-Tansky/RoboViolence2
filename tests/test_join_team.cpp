// ROBO-201: a team change made between a client's player info and the end of its join handshake (admin `move`,
// autobalance) is broadcast while the client still drops game packets, so the handshake resends the joiner its own team.
// ROBO-203: the handshake is answered again only after a map download.
#include "server_harness.h"

#include "Console.h"
#include "Game.h"
#include "Scene.h"
#include "Server.h"

#include <cstdio>
#include <cstring>

extern Scene* scene;

// The team the server last sent client `id` for its own slot after `from` in sent() and after that client's
// SERVER_INFO (the client drops game packets before it); -2 when none, -3 when the client got no SERVER_INFO
static int ownTeamSent(UINT4 id, int slot, size_t from)
{
	int team = -2;
	bool welcomed = false;
	for (size_t i = from; i < harness::sent().size(); ++i)
	{
		const harness::SentPacket& p = harness::sent()[i];
		if (p.destination != (INT4)id)
			continue;
		welcomed |= p.typeID == NET_SVCL_SERVER_INFO;
		if (p.typeID != NET_CLSV_SVCL_TEAM_REQUEST || !welcomed || p.data.size() < sizeof(net_clsv_svcl_team_request))
			continue;
		const net_clsv_svcl_team_request* r = (const net_clsv_svcl_team_request*)p.data.data();
		if (r->playerID == slot)
			team = r->teamRequested;
	}
	return welcomed ? team : -3;
}

static void acceptVersion(UINT4 id)
{
	net_clsv_gameversion_accepted accepted = {};
	harness::deliver(id, NET_CLSV_GAMEVERSION_ACCEPTED, accepted);
	harness::tick();
}

// How many SERVER_INFO client `id` got: one per answered handshake
static int welcomes(UINT4 id)
{
	int count = 0;
	for (const harness::SentPacket& p : harness::sent())
		count += p.destination == (INT4)id && p.typeID == NET_SVCL_SERVER_INFO;
	return count;
}

int main(int, char** argv)
{
	if (!harness::start(argv[0]))
		return 1;

	// The real client sends its player info before it accepts the version (ClientRecv.cpp), and the server logs
	// "joined the game" on the info. An admin moves the player right then.
	UINT4 a = harness::connect();
	net_clsv_svcl_player_info info = {};
	std::snprintf(info.playerName, sizeof(info.playerName), "%s", "Mover");
	harness::deliver(a, NET_CLSV_SVCL_PLAYER_INFO, info);
	harness::tick();
	int slot = harness::slotOf(a);
	CHECK(slot >= 0);
	console->sendCommand("move 0 Mover");
	CHECK(slot >= 0 && scene->server->game->players[slot]->teamID == PLAYER_TEAM_BLUE);

	// The handshake ends with the joiner's own team, sent to it after SERVER_INFO
	size_t before = harness::sent().size();
	acceptVersion(a);
	CHECK(ownTeamSent(a, slot, before) == PLAYER_TEAM_BLUE);

	// A joiner still in spectator gets no team message: nothing changed for it
	UINT4 b = harness::connect();
	net_clsv_svcl_player_info infoB = {};
	std::snprintf(infoB.playerName, sizeof(infoB.playerName), "%s", "Watcher");
	harness::deliver(b, NET_CLSV_SVCL_PLAYER_INFO, infoB);
	harness::tick();
	before = harness::sent().size();
	acceptVersion(b);
	CHECK(harness::slotOf(b) >= 0 && ownTeamSent(b, harness::slotOf(b), before) == -2);

	// ROBO-203: a repeated handshake is ignored, except once after a whole map download
	CHECK(welcomes(b) == 1);
	acceptVersion(b);
	CHECK(welcomes(b) == 1);
	net_clsv_map_request map = {};
	std::snprintf(map.mapName, sizeof(map.mapName), "%s", "DirtyTroll");
	harness::deliver(b, NET_CLSV_MAP_REQUEST, map);
	harness::tick();
	acceptVersion(b); // the download has started, not ended
	CHECK(welcomes(b) == 1);
	bool ended = false, isPadded = true;
	size_t seen = 0;
	for (int i = 0; i < 3000 && !ended; ++i)
	{
		harness::tick();
		for (; seen < harness::sent().size(); ++seen)
		{
			const harness::SentPacket& p = harness::sent()[seen];
			if (p.typeID != NET_SVCL_MAP_CHUNK)
				continue;
			net_svcl_map_chunk chunk;
			std::memcpy(&chunk, p.data.data(), sizeof(chunk));
			ended |= chunk.size == 0;
			for (size_t k = chunk.size; k < sizeof(chunk.data); ++k)
				isPadded &= chunk.data[k] == 0;
		}
	}
	CHECK(ended);
	CHECK(isPadded); // ROBO-422: nothing after the map's last bytes
	acceptVersion(b);
	acceptVersion(b);
	CHECK(welcomes(b) == 2);

	// ROBO-422: nor is anything left after a short skin, or a short address on its way to the master
	Player& joined = *scene->server->game->players[harness::slotOf(b)];
	const size_t length = std::strlen(joined.playerIP);
	CHECK(std::string(joined.playerIP + length, sizeof(joined.playerIP) - length) == std::string(sizeof(joined.playerIP) - length, '\0'));
	joined.skin = "";
	harness::sent().clear();
	console->sendCommand(CString("forceplayerspawn %d 5 5", harness::slotOf(b)));
	bool spawned = false;
	for (const harness::SentPacket& p : harness::sent())
		if (p.typeID == NET_SVCL_PLAYER_SPAWN)
		{
			net_svcl_player_spawn spawn;
			std::memcpy(&spawn, p.data.data(), sizeof(spawn));
			spawned = true;
			CHECK(std::string(spawn.skin, sizeof(spawn.skin)) == std::string(sizeof(spawn.skin), '\0'));
		}
	CHECK(spawned);

	// ROBO-422: a relayed text leaves without the bytes its sender had after the '\0'
	net_clsv_svcl_chat chat;
	std::memset(&chat, 'x', sizeof(chat));
	chat.teamID = -2;
	std::strcpy(chat.message, "hi");
	net_clsv_svcl_player_update_skin skin;
	std::memset(&skin, 'x', sizeof(skin));
	std::strcpy(skin.skin, "a");
	harness::sent().clear();
	harness::deliver(b, NET_CLSV_SVCL_CHAT, chat);
	harness::deliver(b, NET_CLSV_SVCL_PLAYER_UPDATE_SKIN, skin);
	int relayed = 0;
	for (const harness::SentPacket& p : harness::sent())
	{
		if (p.typeID == NET_CLSV_SVCL_CHAT && p.data[1] == 'h') // not the server's own welcome
		{
			std::memcpy(&chat, p.data.data(), sizeof(chat));
			CHECK(std::string(chat.message, sizeof(chat.message)) == "hi" + std::string(sizeof(chat.message) - 2, '\0'));
			++relayed;
		}
		if (p.typeID == NET_CLSV_SVCL_PLAYER_UPDATE_SKIN)
		{
			std::memcpy(&skin, p.data.data(), sizeof(skin));
			CHECK(std::string(skin.skin, sizeof(skin.skin)) == "a" + std::string(sizeof(skin.skin) - 1, '\0'));
			++relayed;
		}
	}
	CHECK(relayed == 2);

	harness::stop();
	if (harness::failures() == 0)
		std::printf("ok: join team\n");
	return harness::failures() ? 1 : 0;
}
