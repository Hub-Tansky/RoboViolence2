// The UDP side of babonet takes only packets that fit their datagram and their type (ROBO-407), and holds no more
// confirmations than it has room for (ROBO-409). A plain UDP socket plays the remote peer. A packet on the wire:
// interface (1 byte), ID (4), type (2), size (2), data. The sanitizer build checks the memory accesses.
#include "baboNet.h"

#ifdef _WIN32
#	include <winsock2.h>
#else
#	include <arpa/inet.h>
#	include <fcntl.h>
#	include <netinet/in.h>
#	include <sys/socket.h>
#endif

#include <chrono>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <thread>
#include <vector>

static const unsigned short PORT = 10211;
static const char SYSTEM = 0, USER = 1; // INTERFACE_* in engine/babonet/src/cUDPpacket.h
static const unsigned short ACK = 0, PEER = 1, DEMAND = 2, CONFIRM = 3; // TYPE_*, same file
static const size_t HEADER = 9;

static int failures = 0;

static void check(bool ok, const char* what)
{
	if (ok)
		return;
	std::printf("FAIL: %s\n", what);
	++failures;
}

static std::string packet(char interfaceID, UINT4 id, unsigned short type, unsigned short size, const std::string& data)
{
	std::string p(1, interfaceID);
	p.append((const char*)&id, 4).append((const char*)&type, 2).append((const char*)&size, 2);
	return p + data;
}

static std::string packet(char interfaceID, UINT4 id, unsigned short type, const std::string& data)
{
	return packet(interfaceID, id, type, (unsigned short)data.size(), data);
}

// One remote peer: a new local port, so babonet sees a new address. The socket stays open until the test ends: the system
// could give a closed one's port to a later Remote, which babonet would take for the old peer
struct Remote
{
	int fd = (int)socket(AF_INET, SOCK_DGRAM, 0);
	bool bound = true;
	std::set<UINT4> acked;
	int userPackets = 0;
	size_t largest = 0;

	// host > 0: from 127.0.0.<1 + host>, which macOS doesn't have
	explicit Remote(int host = 0, unsigned short port = 0)
	{
		if (host)
		{
			sockaddr_in from;
			std::memset(&from, 0, sizeof(from));
			from.sin_family = AF_INET;
			from.sin_addr.s_addr = htonl(INADDR_LOOPBACK + host);
			from.sin_port = htons(port);
			bound = bind(fd, (sockaddr*)&from, sizeof(from)) == 0;
		}
#ifdef _WIN32
		u_long on = 1;
		ioctlsocket(fd, FIONBIO, &on);
#else
		fcntl(fd, F_SETFL, O_NONBLOCK);
#endif
	}

	void closeSocket()
	{
#ifdef _WIN32
		closesocket(fd);
#else
		close(fd);
#endif
	}

	void send(const std::string& datagram, unsigned short port = PORT)
	{
		sockaddr_in to;
		std::memset(&to, 0, sizeof(to));
		to.sin_family = AF_INET;
		to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		to.sin_port = htons(port);
		sendto(fd, datagram.data(), (int)datagram.size(), 0, (sockaddr*)&to, sizeof(to));
	}

	// Reads what babonet sent back
	void receive()
	{
		char buf[4096];
		int n;
		while ((n = (int)recv(fd, buf, sizeof(buf), 0)) > 0)
		{
			if ((size_t)n > largest)
				largest = n;
			for (size_t at = 0; at + HEADER <= (size_t)n;)
			{
				unsigned short type, size;
				std::memcpy(&type, buf + at + 5, 2);
				std::memcpy(&size, buf + at + 7, 2);
				if (buf[at] == USER)
					++userPackets;
				for (size_t i = 0; buf[at] == SYSTEM && type == ACK && i + 4 <= size; i += 4)
				{
					UINT4 id;
					std::memcpy(&id, buf + at + HEADER + i, 4);
					acked.insert(id);
				}
				at += HEADER + size;
			}
		}
	}
};

struct Received
{
	int packets = 0;
	int lastType = -1;
	int lastSize = -1;
	std::string lastData;
	int newPeer = 0;
};

static std::vector<int> livePeers; // the game deletes a peer after 5 s, the test between its parts

static void deletePeers()
{
	for (int id : livePeers)
		bb_peerDelete(id, true);
	livePeers.clear();
}

static void frame(Remote& remote, Received& got)
{
	std::this_thread::sleep_for(std::chrono::milliseconds(5));
	bool isNew = false;
	int id = bb_peerUpdate(0.2f, isNew);
	if (id > 0 && isNew)
	{
		got.newPeer = id;
		livePeers.push_back(id);
	}
	INT4 from;
	while (char* data = bb_peerReceive(&from, &got.lastType, &got.lastSize))
	{
		++got.packets;
		got.lastData.assign(got.lastSize ? data : "", got.lastSize);
	}
	remote.receive();
}

// Updates babonet until done(got) holds, at most 10 s
template <typename Done>
static Received runUntil(Remote& remote, Done done)
{
	Received got;
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
	while (!done(got) && std::chrono::steady_clock::now() < deadline)
		frame(remote, got);
	return got;
}

static Received runUntilPackets(Remote& remote, int packets)
{
	return runUntil(remote, [packets](const Received& got)
					{ return got.packets >= packets; });
}

// The datagram brings no packet and babonet still serves the same peer
static void dropped(const char* what, const std::string& datagram)
{
	Remote remote;
	remote.send(datagram);
	Received got;
	for (int i = 0; i < 5; ++i)
		frame(remote, got); // nothing to wait for: nothing may arrive
	check(got.packets == 0, what);

	Remote next;
	next.send(packet(USER, 1, 50, "hello"));
	got = runUntilPackets(next, 1);
	check(got.packets == 1 && got.lastData == "hello", what);
	deletePeers();
}

int main()
{
	bb_init();
	bb_peerBindPort(PORT);

	{
		Remote remote;
		remote.send(packet(USER, 1, 7, "first") + packet(USER, 2, 8, "") + packet(USER, 3, 9, "third"));
		Received got = runUntilPackets(remote, 3);
		check(got.packets == 3 && got.lastType == 9 && got.lastSize == 5 && got.lastData == "third", "three packets in one datagram");
		remote.send(packet(USER, 4, 8, ""));
		got = runUntilPackets(remote, 1);
		check(got.packets == 1 && got.lastType == 8 && got.lastSize == 0, "a packet without data has size 0");
	}

	dropped("size larger than the datagram", packet(USER, 1, 7, 60000, "abc"));
	dropped("size one byte larger than the datagram", packet(USER, 1, 7, 4, "abc"));
	for (size_t n = 1; n < HEADER; ++n)
		dropped("header cut short", packet(USER, 1, 7, "").substr(0, n));
	{
		Remote remote;
		remote.send(packet(USER, 1, 7, "whole") + packet(USER, 2, 7, 100, "cut"));
		Received got = runUntilPackets(remote, 1);
		check(got.packets == 1 && got.lastData == "whole", "only the whole packet of a datagram arrives");
	}

	for (size_t n = 0; n < 8; ++n)
		dropped("acks", packet(SYSTEM, 1, ACK, std::string(n, '\1')));
	for (size_t n = 0; n < 4; ++n)
	{
		dropped("short confirm", packet(SYSTEM, 1, CONFIRM, std::string(n, '\1')));
		dropped("short demand", packet(SYSTEM, 1, DEMAND, std::string(n, '\1')));
	}
	for (size_t n : {size_t(0), size_t(1), size_t(16), size_t(17)})
		dropped("short peer address", packet(SYSTEM, 1, PEER, std::string(n, '1')));
	dropped("peer address without its end", packet(SYSTEM, 1, PEER, std::string(18, '1')));

	{
		Remote remote; // more packets in one update than a peer has room for confirmations
		std::string datagram;
		for (UINT4 id = 1; id <= 110; ++id)
			datagram += packet(USER, id, 7, "");
		remote.send(datagram);
		Received got = runUntilPackets(remote, 110);
		check(got.packets == 110, "110 packets in one datagram all arrive");
		runUntil(remote, [&](const Received&)
				 { return remote.acked.size() >= 100; });
		remote.send(datagram.substr(100 * HEADER)); // the sender repeats what was not confirmed
		runUntil(remote, [&](const Received&)
				 { return remote.acked.size() >= 110; });
		check(remote.acked.size() == 110, "every packet is confirmed in the end");
	}
	{
		Remote remote; // outgoing packets and a full set of confirmations in the same update
		remote.send(packet(USER, 1, 7, ""));
		int peer = runUntil(remote, [&](const Received& got)
							{ return got.newPeer > 0 && remote.acked.size() == 1; })
					   .newPeer;
		check(peer > 0, "a new peer is reported");
		std::string data(390, 'x');
		bb_peerSend(peer, &data[0], 7, 390);
		bb_peerSend(peer, &data[0], 7, 300);
		std::string datagram;
		for (UINT4 id = 2; id <= 101; ++id)
			datagram += packet(USER, id, 7, "");
		remote.send(datagram);
		runUntil(remote, [&](const Received&)
				 { return remote.userPackets >= 2 && remote.acked.size() >= 101; });
		check(remote.userPackets == 2, "both outgoing packets arrive");
		check(remote.acked.size() == 101, "every confirmation arrives");
		check(remote.largest <= 800, "no datagram is larger than the send buffer");
	}

	{
		Remote remote; // packets that wait for a missing one are held up to a limit, and still arrive in the end
		remote.send(packet(USER, 1, 7, ""));
		runUntilPackets(remote, 1);
		for (UINT4 from = 3; from < 303; from += 100)
		{
			std::string datagram;
			for (UINT4 id = from; id < from + 100; ++id)
				datagram += packet(USER, id, 7, "");
			remote.send(datagram);
		}
		Received got;
		for (int i = 0; i < 5; ++i)
			frame(remote, got); // nothing may arrive before packet 2
		check(got.packets == 0, "packets wait for the missing one");
		remote.send(packet(USER, 2, 7, ""));
		got = runUntilPackets(remote, 129);
		for (int i = 0; i < 5; ++i)
			frame(remote, got);
		check(got.packets == 129, "128 packets were held, the rest dropped");
		check(remote.acked.count(131) == 0, "a dropped packet isn't confirmed");
		std::string repeat;
		for (UINT4 id = 131; id < 231; ++id)
			repeat += packet(USER, id, 7, "");
		remote.send(repeat);
		got = runUntilPackets(remote, 100);
		check(got.packets == 100, "a dropped packet arrives when its sender repeats it");
	}
	std::vector<Remote> sharing(32);
	deletePeers();
	{
		Remote lan;
		const unsigned short LAN_PORT = 11111; // BB_BROADCAST_PORT
		lan.send(packet(USER, 0, 7, "lan"), LAN_PORT);
		const bool lanArrives = runUntilPackets(lan, 1).packets == 1; // else another program has the port
		std::vector<Remote>& remotes = sharing; // each peer may hold 128 packets, all of them together 1024
		for (Remote& remote : remotes)
		{
			remote.send(packet(USER, 1, 7, ""));
			runUntilPackets(remote, 1);
		}
		Received got;
		for (Remote& remote : remotes)
		{
			const bool last = &remote == &remotes[7]; // the 1024th packet comes from this one
			std::string first, second;
			for (UINT4 id = 3; id <= (last ? 129 : 130); ++id)
				(id < 100 ? first : second) += packet(USER, id, 7, "");
			remote.send(first);
			remote.send(second);
			frame(remote, got);
			if (last)
			{
				lan.send(packet(USER, 0, 7, ""), LAN_PORT);
				remote.send(packet(USER, 1, 7, "")); // one update reads this with the LAN packet, then the next
				remote.send(packet(USER, 130, 7, ""));
				for (int i = 0; i < 3; ++i)
					frame(remote, got);
				check(remote.acked.count(130) != 0, "a waiting LAN packet takes none of the 1024 places");
				got = Received();
			}
		}
		check(got.packets == 0, "packets of 32 peers wait for the missing ones");
		if (!lanArrives)
			std::printf("SKIP: no LAN packets arrive, another program has UDP port %d\n", LAN_PORT);
		else
		{
			lan.send(packet(USER, 0, 7, "full"), LAN_PORT);
			got = runUntilPackets(lan, 1);
			check(got.packets == 1 && got.lastData == "full", "a LAN packet still arrives when no more are held");
		}
		remotes[31].send(packet(USER, 2, 7, "next"));
		got = runUntilPackets(remotes[31], 1);
		check(got.packets == 1 && got.lastData == "next", "the next packet in order still arrives when no more are held");
		got = Received();
		for (size_t i = 0; i < 31; ++i)
		{
			remotes[i].send(packet(USER, 2, 7, ""));
			frame(remotes[i], got);
		}
		for (int i = 0; i < 5; ++i)
			frame(remotes[0], got);
		check(got.packets == 1024 + 31, "all peers together held 1024 packets");
		deletePeers();
	}
	bb_peerShutdown();
	for (Remote& remote : sharing)
		remote.closeSocket(); // a process may keep only 256 open on macOS
	livePeers.clear();
	bb_peerBindPort(PORT);
	{
		char nothing[1] = "";
		char ip[] = "127.0.0.1";
		livePeers.push_back(bb_peerSend(ip, 0, nothing, 7, 0, true)); // a send that fails
		Remote remote;
		remote.send(packet(USER, 1, 7, ""));
		Received got = runUntil(remote, [&remote](const Received&)
								{ return remote.acked.count(1) != 0; });
		check(got.packets == 1 && remote.acked.count(1) != 0, "a peer after one that can't be sent to is still served");
		check(got.newPeer != 0, "and is reported");
		deletePeers();
	}
	{
		Remote remote; // addresses another peer names are not taken
		std::string address("192.0.2.1");
		address.resize(18, '1');
		for (int i = 0; i < 20; ++i)
			remote.send(packet(SYSTEM, 1, PEER, address));
		Received got;
		for (int i = 0; i < 30; ++i)
			frame(remote, got);
		check(livePeers.size() == 1, "a peer can't add others");
		deletePeers();
	}
	{
		std::vector<Remote> remotes(160);
		Received got;
		for (size_t i = 0; i < remotes.size(); ++i)
		{
			remotes[i].send(packet(USER, 1, 7, ""));
			if (i % 20 == 19) // one update reads up to 29 datagrams
				frame(remotes[0], got);
		}
		for (int i = 0; i < 180; ++i) // reports one new peer per update
			frame(remotes[0], got);
		check(livePeers.size() == 32, "at most 32 peers from one address");
		deletePeers();
		Remote next;
		next.send(packet(USER, 1, 50, "hello"));
		got = runUntilPackets(next, 1);
		check(got.packets == 1 && got.lastData == "hello", "deleted peers make room for a new one");
		deletePeers();
	}
	{
		Remote remote; // LAN port: a numbered packet, which would wait for the ones before it, takes no place
		const unsigned short LAN_PORT = 11111; // BB_BROADCAST_PORT
		remote.send(packet(USER, 0, 7, "lan"), LAN_PORT);
		if (runUntilPackets(remote, 1).packets == 1) // else another program has the port
		{
			Received got;
			for (UINT4 id = 2; id < 202; ++id)
			{
				remote.send(packet(USER, id, 7, ""), LAN_PORT);
				if (id % 20 == 0)
					frame(remote, got);
			}
			remote.send(packet(USER, 0, 7, "last"), LAN_PORT);
			got = runUntilPackets(remote, 1);
			check(got.packets == 1 && got.lastData == "last", "numbered LAN packets are ignored");
		}
	}
#ifdef __linux__ // macOS has one loopback address, and Windows reports each closed port to the socket
	{
		Remote next(200, 19999);
		Received got;
		for (int i = 0; i < 4200; ++i)
		{
			Remote remote(1 + i / 30, 20000 + i);
			remote.send(packet(USER, 1, 7, ""));
			close(remote.fd); // more than a process may keep open
			if (i % 20 == 19)
				frame(next, got);
			if (i == 3999)
			{
				Remote early(201, 19998);
				early.send(packet(USER, 1, 50, "hello"));
				for (int j = 0; j < 10; ++j)
					frame(early, got);
				check(!early.acked.empty(), "room for a new peer after 4000");
			}
		}
		next.send(packet(USER, 1, 50, "hello"));
		for (int i = 0; i < 10; ++i)
			frame(next, got);
		check(next.acked.empty(), "at most 4096 peers");
	}
#endif
	bb_peerShutdown();

	if (failures)
		return 1;
	std::printf("ok: UDP packets are checked against their datagram and type\n");
	return 0;
}
