// ROBO-017: a WebSocket client and a TCP client on one server exchange the same batches; frames no browser sends, and
// clients past the server's limit, are dropped without touching the others. ROBO-426: the proxy names the players. ROBO-477: a taken port is an error.
#include "baboNet.h"
#include "md5class.h"

#ifdef _WIN32
#	include <winsock2.h>
#	include <ws2tcpip.h>
#else
#	include <arpa/inet.h>
#	include <netinet/in.h>
#	include <sys/socket.h>
#	include <unistd.h>
#endif
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

static const unsigned short tcpPort = 10211, webPort = 10212, takenPort = 10214; // unused by other tests: ctest -j runs them side by side

static int failures = 0;
#define CHECK(cond)                                                     \
	do                                                                  \
	{                                                                   \
		if (!(cond))                                                    \
		{                                                               \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                                 \
		}                                                               \
	} while (0)

struct Peer
{
	int fd = -1;
	std::string got; // raw bytes from the server
	bool closed = false;
	unsigned int counter = 0;
};
static std::vector<INT4> events; // what bb_serverUpdate reported
static char newIP[16]; // of the last client it reported

// macOS reports the close of a client with unread answers only after about 5 s
static void waitForEvent()
{
	const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
	while (events.empty() && std::chrono::steady_clock::now() < end)
		if (INT4 r = bb_serverUpdate(1 / 30.0f, UPDATE_SEND_RECV))
			events.push_back(r);
		else
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

static void closePeer(Peer& p)
{
#ifdef _WIN32
	closesocket(p.fd);
#else
	close(p.fd);
#endif
}

// Server frames, and what arrives at the peer in them, until it has `want` bytes, is closed, or 2 s passed
static void run(Peer& p, size_t want)
{
	for (int frame = 0; frame < 200 && !p.closed && p.got.size() < want; ++frame)
	{
		if (INT4 r = bb_serverUpdate(1 / 30.0f, UPDATE_SEND_RECV, newIP))
			events.push_back(r);
		fd_set readable;
		FD_ZERO(&readable);
		FD_SET((unsigned int)p.fd, &readable);
		timeval wait = {0, 10000};
		if (select(p.fd + 1, &readable, nullptr, nullptr, &wait) < 1)
			continue;
		char part[4096];
		const int n = (int)recv(p.fd, part, sizeof(part), 0);
		if (n <= 0)
			p.closed = true;
		else
			p.got.append(part, n);
	}
}

static void put(const Peer& p, const std::string& bytes)
{
	CHECK(send(p.fd, bytes.data(), (int)bytes.size(), 0) == (int)bytes.size());
}

// A client's frame, masked as browsers must
static std::string frame(int opcode, const std::string& payload, bool masked = true)
{
	const char mask[4] = {1, 2, 3, 4};
	std::string out(1, (char)(0x80 | opcode));
	if (payload.size() < 126)
		out += (char)((masked ? 0x80 : 0) | payload.size());
	else
		out += '\xFE', out += (char)(payload.size() >> 8), out += (char)payload.size();
	if (masked)
		out.append(mask, 4);
	for (size_t i = 0; i < payload.size(); ++i)
		out += (char)(payload[i] ^ (masked ? mask[i % 4] : 0));
	return out;
}

static std::string batch(Peer& p, int type, const std::string& data)
{
	CMD5 md5(std::to_string(++p.counter).c_str());
	const char* digest = md5.getMD5Digest();
	std::string out = std::string("RND1") + digest[1] + digest[3] + digest[5] + digest[7] + '\1';
	for (int value : {(int)data.size(), type})
		out += (char)value, out += (char)(value >> 8);
	return out + data;
}

static Peer dial(unsigned short port)
{
	Peer p;
	p.fd = (int)socket(AF_INET, SOCK_STREAM, 0);
	sockaddr_in to = {};
	to.sin_family = AF_INET;
	to.sin_port = htons(port);
	to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	CHECK(connect(p.fd, (sockaddr*)&to, sizeof(to)) == 0);
	return p;
}

// Connects; a web peer also shakes hands. Leaves the 37-byte greeting read
static Peer join(bool web, const std::string& headers = "")
{
	Peer p = dial(web ? webPort : tcpPort);
	if (web)
	{
		// The request comes in two parts
		put(p, "GET / HTTP/1.1\r\nHost: localhost\r\nupgrade: WebSocket\r\nConnection: keep-alive, Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-");
		for (int i = 0; i < 5; ++i)
			bb_serverUpdate(1 / 30.0f, UPDATE_SEND_RECV);
		put(p, "Key: AAAAAAAAAAAAAAAAAAAAAA==\r\n" + headers + "\r\n");
		run(p, 1);
		if (p.closed)
			return p;
		const size_t end = p.got.find("\r\n\r\n");
		CHECK(end != std::string::npos && p.got.find("HTTP/1.1 101 ") == 0);
		CHECK(p.got.find("Sec-WebSocket-Accept: ICX+Yqv66kxgM0FcWaLWlFLwTAI=\r\n") != std::string::npos);
		p.got.erase(0, end + 4);
		run(p, 2 + 37);
		CHECK(p.got.size() == 39 && p.got[0] == '\x82' && p.got[1] == 37); // one binary frame
		p.got.erase(0, 2);
	}
	else
		run(p, 37);
	if (p.got.size() == 37)
		std::memcpy(&p.counter, p.got.data() + 33, 4);
	p.got.clear();
	return p;
}

static bool received(UINT4 from, int wantType, const std::string& want)
{
	UINT4 id = 0;
	int type = 0, size = 0;
	const char* data = bb_serverReceive(id, type, &size);
	return data && id == from && type == wantType && std::string(data, size) == want;
}

int main()
{
	CHECK(bb_init() == 0 && bb_serverCreate(false, 3, tcpPort, webPort) == 0);
#ifdef __linux__
	// Not encrypted, so for a proxy on this machine only: a port open to all would answer on any loopback address
	const int fd = (int)socket(AF_INET, SOCK_STREAM, 0);
	sockaddr_in other = {};
	other.sin_family = AF_INET;
	other.sin_port = htons(webPort);
	other.sin_addr.s_addr = htonl(INADDR_LOOPBACK + 1);
	CHECK(connect(fd, (sockaddr*)&other, sizeof(other)) == -1);
	close(fd);
#endif
	Peer tcp = join(false), web = join(true);
	CHECK(events.size() == 2 && events[0] > 0 && events[1] > 0);
	const UINT4 tcpID = events[0], webID = events[1];
	events.clear();

	// The same batch over both; the web client cuts it anywhere, with a ping in between, and one frame needs a long length
	const std::string big(300, 'y');
	put(tcp, batch(tcp, 42, "hello"));
	run(tcp, 1);
	CHECK(received(tcpID, 42, "hello"));
	const std::string bytes = batch(web, 42, "hello");
	put(web, frame(2, bytes.substr(0, 3)) + frame(9, "are you there") + frame(0, bytes.substr(3)) + frame(2, batch(web, 43, big)));
	run(web, 15);
	CHECK(web.got == std::string("\x8A\x0D", 2) + "are you there"); // the pong
	web.got.clear();
	CHECK(received(webID, 42, "hello"));
	CHECK(received(webID, 43, big));

	// The server's broadcast: the same bytes, in a frame for the web client
	char text[] = "news";
	bb_serverSend(text, 4, 44);
	run(tcp, 17);
	run(web, 19);
	CHECK(tcp.got.size() == 17 && tcp.got.substr(9) == std::string("\4\0\x2C\0news", 8));
	CHECK(web.got.size() == 19 && web.got.substr(0, 2) == "\x82\x11" && web.got.substr(11) == tcp.got.substr(9));
	CHECK(events.empty());

	// A full server turns the next clients away and keeps the others
	Peer third = join(true);
	CHECK(events.size() == 1 && events[0] > 0);
	INT4 thirdID = events[0];
	events.clear();
	for (bool isWeb : {true, false})
	{
		Peer extra = join(isWeb);
		CHECK(extra.closed);
		closePeer(extra);
	}
	// Nor does it touch what is opened next: a descriptor closed twice is somebody else's by then
	Peer later[4];
	for (Peer& p : later)
		p.fd = (int)socket(AF_INET, SOCK_STREAM, 0);
	tcp.got.clear();
	bb_serverSend(text, 4, 44);
	run(tcp, 17);
	CHECK(tcp.got.size() == 17 && events.empty());
	for (int i = 0; i < 30; ++i) // it looks at waiting connections every 0.5 s
		bb_serverUpdate(1 / 30.0f, UPDATE_SEND_RECV);
	for (Peer& p : later)
	{
		int type = 0;
		socklen_t size = sizeof(type);
		CHECK(getsockopt(p.fd, SOL_SOCKET, SO_TYPE, (char*)&type, &size) == 0);
		closePeer(p);
	}

	// What a client sent before its close still counts
	put(third, frame(2, batch(third, 45, "bye")) + frame(8, ""));
	std::this_thread::sleep_for(std::chrono::milliseconds(50));
	CHECK(bb_serverUpdate(1 / 30.0f, UPDATE_RECV) == 0);
	CHECK(received(thirdID, 45, "bye"));
	third.got.clear();
	run(third, 9999);
	CHECK(third.closed && events.size() == 1 && events[0] == -thirdID);
	events.clear();
	closePeer(third);

	// One that sends pings and reads nothing can't stop the server
	third = join(true);
	CHECK(events.size() == 1 && events[0] > 0);
	thirdID = events[0];
	events.clear();
	std::string pings;
	for (int i = 0; i < 15; ++i)
		pings += frame(9, std::string(125, 'p'));
	std::atomic<bool> isDone(false);
	std::thread watch([&]
					  {
						  for (int i = 0; i < 200 && !isDone; ++i)
							  std::this_thread::sleep_for(std::chrono::milliseconds(100));
						  if (!isDone)
							  std::puts("FAIL the server waits for a client that doesn't read"), std::fflush(stdout), std::_Exit(1); });
	for (int i = 0; i < 4000; ++i)
	{
		put(third, pings);
		CHECK(bb_serverUpdate(1 / 30.0f, UPDATE_RECV) == 0);
	}
	isDone = true;
	watch.join();
	closePeer(third);
	third = Peer();
	waitForEvent();
	CHECK(events.size() == 1 && events[0] == -thirdID);
	events.clear();

	// Clients that never shake hands keep no TCP client out
	Peer idle[3]; // as many as may wait
	for (Peer& p : idle)
	{
		p = dial(webPort);
		bb_serverUpdate(1 / 30.0f, UPDATE_SEND_RECV);
	}
	Peer player = join(false);
	CHECK(!player.closed && events.size() == 1 && events[0] > 0);
	const INT4 playerID = events[0];
	events.clear();
	closePeer(player);
	waitForEvent();
	CHECK(events.size() == 1 && events[0] == -playerID);
	events.clear();
	// All of them are given up in one go once their 5 s are over
	std::this_thread::sleep_for(std::chrono::milliseconds(5100));
	for (int i = 0; i < 16; ++i) // it looks at them every 0.5 s
		bb_serverUpdate(1 / 30.0f, UPDATE_SEND_RECV);
	for (Peer& p : idle)
	{
		char none;
		fd_set readable;
		FD_ZERO(&readable);
		FD_SET((unsigned int)p.fd, &readable);
		timeval wait = {0, 100000};
		CHECK(select(p.fd + 1, &readable, nullptr, nullptr, &wait) == 1 && recv(p.fd, &none, 1, 0) <= 0);
		closePeer(p);
	}

	third = join(true);
	CHECK(events.size() == 1 && events[0] > 0);
	thirdID = events[0];
	events.clear();

	// Not a browser: an unmasked frame, then a plain HTTP request
	put(third, frame(2, "RND1", false));
	third.got.clear();
	for (int i = 0; i < 3 && !third.closed; ++i)
		third.got.clear(), run(third, 1);
	CHECK(third.closed && events.size() == 1 && events[0] == -thirdID);
	events.clear();
	Peer http = dial(webPort);
	put(http, "GET / HTTP/1.1\r\nHost: localhost\r\n\r\n");
	run(http, 1);
	CHECK(http.closed && http.got.empty() && events.empty());

	// The place the dropped client left is free again, and the clients turned away left nothing behind
	Peer last = join(false);
	CHECK(!last.closed && events.size() == 1 && events[0] > 0);

	for (Peer* p : {&tcp, &web, &third, &http, &last})
		closePeer(*p);

	// ROBO-426: the proxy names each browser player; its own word is the last address
	CHECK(bb_serverCreate(false, 3, tcpPort, webPort, "127.0.0.1") == 0);
	Peer one = join(true, "X-Forwarded-For: 198.51.100.1, 203.0.113.5\r\n");
	CHECK(std::string(newIP) == "203.0.113.5");
	Peer two = join(true, "X-Forwarded-For: 198.51.100.1\r\nX-Forwarded-For: 203.0.113.6\r\n");
	CHECK(std::string(newIP) == "203.0.113.6");
	Peer six = join(true, "X-Forwarded-For: 2001:db8::1\r\n");
	CHECK(six.closed && std::string(newIP) == "203.0.113.6");
	// Anyone but the proxy is turned away
	CHECK(bb_serverCreate(false, 3, tcpPort, webPort, "203.0.113.1") == 0);
	Peer stranger = dial(webPort);
	run(stranger, 1);
	CHECK(stranger.closed && stranger.got.empty());
	for (Peer* p : {&one, &two, &six, &stranger})
		closePeer(*p);
	bb_serverShutdown();

	// ROBO-477: no server while another program listens on the port
	Peer holder;
	holder.fd = (int)socket(AF_INET, SOCK_STREAM, 0);
	const int on = 1; // as older game servers do: on Windows such a port can be shared
	setsockopt(holder.fd, SOL_SOCKET, SO_REUSEADDR, (const char*)&on, sizeof(on));
	sockaddr_in any = {};
	any.sin_family = AF_INET;
	any.sin_port = htons(takenPort);
	CHECK(bind(holder.fd, (sockaddr*)&any, sizeof(any)) == 0 && listen(holder.fd, 1) == 0);
	CHECK(bb_serverCreate(false, 3, takenPort) == 2);
	CHECK(bb_serverShutdown() == 1); // nothing left to shut down
	closePeer(holder);
	CHECK(bb_serverCreate(false, 3, takenPort) == 0);
	bb_serverShutdown();
	CHECK(bb_serverCreate(false, 3, 11111) == 1); // reserved, not taken
	if (!failures)
		std::printf("ok: WebSocket and TCP clients share a server\n");
	return failures;
}
