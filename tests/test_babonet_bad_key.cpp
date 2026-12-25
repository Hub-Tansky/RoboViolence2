// ROBO-068: a peer whose first bytes, short of a full key, aren't "RND1" is dropped from the server's client list,
// as a wrong full key is. bb_serverUpdate reports the drop as -(NetID).
// ROBO-194, ROBO-402: a valid batch (key, header, data) read one byte at a time arrives.
#include "baboNet.h"
#include "md5class.h"

#ifdef _WIN32
#	include <winsock2.h>
#else
#	include <arpa/inet.h>
#	include <netinet/in.h>
#	include <netinet/tcp.h>
#	include <sys/socket.h>
#	include <unistd.h>
#endif
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

static const unsigned short port = 10210; // unused by other tests: ctest -j runs them side by side

// A valid first batch of a client: version, 4 digits of the MD5 of the packet ID (cClient::GetPendingID; the
// server's greeting ends in the ID before it), 1 packet
static std::string validBatch(int fd)
{
	char greeting[37];
	for (int have = 0, got = 0; have < (int)sizeof(greeting); have += got)
		if ((got = (int)recv(fd, greeting + have, sizeof(greeting) - have, 0)) <= 0)
			return "";
	unsigned int id;
	memcpy(&id, greeting + 33, sizeof(id));
	std::string number = std::to_string(id + 1);
	CMD5 md5(number.c_str());
	const char* digest = md5.getMD5Digest();
	const char message[] = {1, 0, 42, 0, 'x'}; // header: 1 data byte, type 42 (little endian); the data
	return std::string("RND1") + digest[1] + digest[3] + digest[5] + digest[7] + '\1' + std::string(message, sizeof(message));
}

// Connects a client and checks whether the server drops it after "XY" (2 of the 9 key bytes, wrong), or receives a
// valid batch sent one byte per server frame
static bool check(bool valid)
{
	int fd = (int)socket(AF_INET, SOCK_STREAM, 0);
	const int one = 1;
	setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char*)&one, sizeof(one)); // each send is its own read
	sockaddr_in to = {};
	to.sin_family = AF_INET;
	to.sin_port = htons(port);
	to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (connect(fd, (sockaddr*)&to, sizeof(to)) != 0)
	{
		std::printf("FAIL: no connection\n");
		return false;
	}
	INT4 accepted = 0, dropped = 0;
	std::string bytes = "XY";
	size_t sent = 0;
	for (int frame = 0, after = 0; frame < 150 && !dropped && after < 30; ++frame)
	{
		char ip[16];
		INT4 r = bb_serverUpdate(1 / 30.0f, UPDATE_SEND_RECV, ip);
		if (r > 0 && !accepted)
		{
			accepted = r;
			if (valid)
				bytes = validBatch(fd);
		}
		else if (r < 0)
			dropped = r;
		if (accepted && sent < bytes.size())
			sent += send(fd, bytes.data() + sent, valid ? 1 : 2, 0);
		else if (accepted)
			++after;
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
#ifdef _WIN32
	closesocket(fd);
#else
	close(fd);
#endif
	UINT4 from = 0;
	int type = 0;
	const char* data = valid && accepted && !dropped ? bb_serverReceive(from, type) : nullptr;
	const INT4 want = valid ? 0 : -accepted;
	if (!accepted || dropped != want || (valid && (!data || data[0] != 'x' || type != 42)))
	{
		std::printf("FAIL: accepted %d, dropped %d (want %d), sent %d bytes, received type %d\n", (int)accepted, (int)dropped, (int)want, (int)sent, type);
		return false;
	}
	return true;
}

int main()
{
	if (bb_init() || bb_serverCreate(false, 4, port))
	{
		std::printf("FAIL: no server\n");
		return 1;
	}
	if (!check(false) || !check(true))
		return 1;
	std::printf("ok: a bad partial key drops the client, a valid batch in 14 reads arrives\n");
	return 0;
}
