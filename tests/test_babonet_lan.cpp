// ROBO-396: two babonet processes on one host, as a local server and client, share the LAN port: both receive a LAN
// broadcast. This process starts itself a second time and sends broadcasts until both have one.
#include "baboNet.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

static const int FPS = 30;
static const int TYPE = 9396; // no other sender on the network uses it

// Up to 10 s of frames, until a broadcast arrived; the sender sends one in each and goes on until `isDone`
static bool receives(const std::atomic<bool>* isDone)
{
	bool isReceived = false;
	for (int frame = 0; frame < 10 * FPS && (!isReceived || (isDone && !*isDone)); ++frame)
	{
		char data[4] = "lan";
		if (isDone)
			bb_peerSend(-1, data, TYPE, sizeof(data));
		bool isNew = false;
		bb_peerUpdate(1.0f / FPS, isNew);
		INT4 from;
		int type, size;
		while (const char* got = bb_peerReceive(&from, &type, &size))
			isReceived |= from == -1 && type == TYPE && size == sizeof(data) && !std::memcmp(got, data, sizeof(data));
		std::this_thread::sleep_for(std::chrono::milliseconds(1000 / FPS));
	}
	return isReceived;
}

int main(int argc, char** argv)
{
	bb_init();
	if (argc > 1)
		return receives(nullptr) ? 0 : 1;

	bool isNew = false;
	bb_peerUpdate(0, isNew); // binds the LAN port before the other process starts
	int other = -1;
	std::atomic<bool> isDone(false);
	const std::string command = std::string("\"") + argv[0] + "\" --receive";
	std::thread process([&]
						{ other = std::system(command.c_str());
						  isDone = true; });
	const bool isHere = receives(&isDone);
	process.join();
	if (!isHere || other != 0)
	{
		std::printf("FAIL: broadcast received here: %d, in the other process: %d\n", isHere, other == 0);
		return 1;
	}
	std::printf("ok: both processes received a LAN broadcast\n");
	return 0;
}
