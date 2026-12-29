// Which LAN games CMaster takes: those that arrive on the LAN port, up to a limit until the next list request (ROBO-449).
// Exit 77 (skipped) when another program has the LAN port.
#include "CMaster.h"
#include "Console.h"
#include "GameVar.h"
#include "Paths.h"
#include "Scene.h"
#include "netPacket.h"

#ifdef _WIN32
#	include <winsock2.h>
#else
#	include <arpa/inet.h>
#	include <netinet/in.h>
#	include <sys/socket.h>
#	include <unistd.h>
#endif
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

// Globals bv2dedicated's main.cpp defines
Scene* scene = 0;
char* bbNetVersion;
void dkwForceQuit() {}

namespace
{
	const unsigned short GAME_PORT = 10212, LAN_PORT = 11111; // BB_BROADCAST_PORT

	class StringInterface : public CStringInterface
	{
	public:
		virtual void updateString(CString* string, char* newValue) { *string = newValue; }
	} stringInterface;

	int failures = 0;

	void check(bool ok, const char* what)
	{
		if (ok)
			return;
		std::printf("FAIL: %s\n", what);
		++failures;
	}

	// babonet shares the port with a game that runs on this computer, which could then get the packets
	bool lanPortFree()
	{
		const int fd = (int)socket(AF_INET, SOCK_DGRAM, 0);
		sockaddr_in at = {};
		at.sin_family = AF_INET;
		at.sin_addr.s_addr = htonl(INADDR_ANY);
		at.sin_port = htons(LAN_PORT);
		const bool isFree = bind(fd, (sockaddr*)&at, sizeof(at)) == 0;
#ifdef _WIN32
		closesocket(fd);
#else
		close(fd);
#endif
		return isFree;
	}

	// One babonet datagram: interface (1 byte), ID (4), type (2), size (2), data
	void sendGame(int fd, unsigned short port, UINT4 id, const char* key)
	{
		net_svcl_broadcast_game_info game = {};
		std::snprintf(game.key, sizeof(game.key), "%s", key);
		const unsigned short type = NET_BROADCAST_GAME_INFO, size = sizeof(game);
		std::string datagram(1, '\1');
		datagram.append((const char*)&id, 4).append((const char*)&type, 2).append((const char*)&size, 2).append((const char*)&game, size);
		sockaddr_in to = {};
		to.sin_family = AF_INET;
		to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		to.sin_port = htons(port);
		sendto(fd, datagram.data(), (int)datagram.size(), 0, (sockaddr*)&to, sizeof(to));
	}

	void update(int frames)
	{
		for (int i = 0; i < frames; ++i)
		{
			master->update(1 / 30.0f);
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
	}

	bool found(int games)
	{
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
		while (master->lanGamesFound() != games && std::chrono::steady_clock::now() < deadline)
			update(1);
		return master->lanGamesFound() == games;
	}
}

int main(int, char** argv)
{
	const char* args[] = {argv[0]};
	bv2::pathsInit(argv[0]);
	dksvarInit(&stringInterface);
	bv2::loadConfigLayers(1, args);
	bb_init();
	bbNetVersion = bb_getVersion();
	console = new Console();
	console->init();
	master = new CMaster();
	if (!lanPortFree())
	{
		std::printf("SKIP: another program has UDP port %d\n", LAN_PORT);
		return 77;
	}
	bb_peerBindPort(GAME_PORT);
	const int fd = (int)socket(AF_INET, SOCK_DGRAM, 0);
	const char* key = "3333113333";

	sendGame(fd, LAN_PORT, 0, key);
	check(found(1), "a game from the LAN port is listed");

	sendGame(fd, LAN_PORT, 0, "wrong");
	sendGame(fd, GAME_PORT, 1, key); // from a peer, in order: it is delivered
	update(30);
	check(master->lanGamesFound() == 1, "a game with a wrong key or from a peer is not listed");

	for (int i = 0; i < 100; ++i)
	{
		sendGame(fd, LAN_PORT, 0, key);
		update(1); // one update reads one LAN datagram
	}
	update(30);
	check(master->lanGamesFound() == 64, "at most 64 LAN games are listed");

	master->requestGames();
	check(master->lanGamesFound() == 0, "a new list request starts over");
	sendGame(fd, LAN_PORT, 0, key);
	check(found(1), "and lists LAN games again");

	delete master;
	master = 0;
	bb_peerShutdown();
	if (failures)
		return 1;
	std::printf("ok: LAN games come from the LAN port only, at most 64\n");
	return 0;
}
