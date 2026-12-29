#include "socket_compat.h"
#include "cTransport.h"

#ifdef BV2_PLATFORM_WINDOWS
#	include <ws2tcpip.h>
#else
#	include <arpa/inet.h>
#endif
#include <cctype>
#include <cstdint>
#include <cstring>

bool cTcpTransport::Send(int fd, const char* data, int size)
{
	for (int sent = 0; sent < size;)
	{
		const int now = bbSend(fd, data + sent, size - sent);
		if (now <= 0)
			return false;
		sent += now;
	}
	return true;
}

int cTcpTransport::Receive(int fd, char* buffer, int size)
{
	return (int)recv(fd, buffer, size, 0);
}

namespace
{
	const size_t MAX_REQUEST = 8192; // a proxy adds headers, a browser its cookies
	const unsigned int MAX_FRAME = 65536; // the game's clients send far less
	enum
	{
		CONTINUATION = 0,
		BINARY = 2,
		CLOSE = 8,
		PING = 9,
		PONG = 10
	};

	uint32_t rotated(uint32_t value, int bits)
	{
		return value << bits | value >> (32 - bits);
	}

	// SHA-1 (FIPS 180-4). RFC 6455 asks for it to tell a WebSocket server from another one, not for security
	std::string sha1(std::string text)
	{
		const uint64_t bits = (uint64_t)text.size() * 8;
		text += '\x80';
		while (text.size() % 64 != 56)
			text += '\0';
		for (int i = 7; i >= 0; --i)
			text += (char)(bits >> (8 * i));
		uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
		for (size_t block = 0; block < text.size(); block += 64)
		{
			uint32_t w[80];
			for (int i = 0; i < 80; ++i)
				if (i < 16)
				{
					w[i] = 0;
					for (int k = 0; k < 4; ++k)
						w[i] = w[i] << 8 | (unsigned char)text[block + i * 4 + k];
				}
				else
					w[i] = rotated(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
			uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
			for (int i = 0; i < 80; ++i)
			{
				const uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d
															 : i < 60	? (b & c) | (b & d) | (c & d)
																		: b ^ c ^ d;
				const uint32_t k = i < 20 ? 0x5A827999 : i < 40 ? 0x6ED9EBA1
													 : i < 60	? 0x8F1BBCDC
																: 0xCA62C1D6;
				const uint32_t next = rotated(a, 5) + f + e + k + w[i];
				e = d, d = c, c = rotated(b, 30), b = a, a = next;
			}
			h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
		}
		std::string digest;
		for (uint32_t part : h)
			for (int i = 3; i >= 0; --i)
				digest += (char)(part >> (8 * i));
		return digest;
	}

	std::string base64(const std::string& bytes)
	{
		const char* const digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		std::string out;
		for (size_t i = 0; i < bytes.size(); i += 3)
		{
			uint32_t group = 0;
			for (size_t k = 0; k < 3; ++k)
				group = group << 8 | (i + k < bytes.size() ? (unsigned char)bytes[i + k] : 0);
			for (size_t k = 0; k < 4; ++k)
				out += i + k > bytes.size() ? '=' : digits[group >> (18 - 6 * k) & 63];
		}
		return out;
	}

	std::string lower(std::string text)
	{
		for (char& c : text)
			c = (char)std::tolower((unsigned char)c);
		return text;
	}

	bool isReady(int fd, bool toWrite)
	{
		fd_set set;
		FD_ZERO(&set);
		FD_SET((unsigned int)fd, &set);
		timeval now = {};
		return select(fd + 1, toWrite ? NULL : &set, toWrite ? &set : NULL, NULL, &now) == 1;
	}

	// The value of a header in an HTTP request, without the spaces around it; "" without one. The last one counts: a
	// proxy may add its X-Forwarded-For after the client's
	std::string headerValue(const std::string& request, const char* name)
	{
		const std::string start = "\r\n" + std::string(name) + ":";
		const size_t at = lower(request).rfind(lower(start));
		if (at == std::string::npos)
			return "";
		const std::string value = request.substr(at + start.size(), request.find("\r\n", at + 2) - at - start.size());
		const size_t first = value.find_first_not_of(" \t"), last = value.find_last_not_of(" \t");
		return first == std::string::npos ? "" : value.substr(first, last - first + 1);
	}
}

std::string cWebSocketTransport::AcceptFor(const std::string& key)
{
	return base64(sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"));
}

int cWebSocketTransport::Open(int fd, in_addr& client)
{
	if (!isReady(fd, false))
		return 0;
	char part[1024];
	const int size = (int)recv(fd, part, sizeof(part), 0);
	if (size <= 0)
		return -1;
	Request.append(part, size);
	const size_t end = Request.find("\r\n\r\n");
	if (end == std::string::npos)
		return Request.size() < MAX_REQUEST ? 0 : -1;
	const std::string key = headerValue(Request, "Sec-WebSocket-Key");
	// Nothing may follow the request: the client speaks again only after the answer
	if (end + 4 != Request.size() || Request.compare(0, 4, "GET ") != 0 || key.size() != 24 ||
		lower(headerValue(Request, "Upgrade")) != "websocket" || headerValue(Request, "Sec-WebSocket-Version") != "13")
		return -1;
	// The last address is the proxy's own word; the client may have sent the ones before it. The game knows IPv4 only
	const std::string forwarded = headerValue(Request, "X-Forwarded-For");
	if (!forwarded.empty() && inet_pton(AF_INET, forwarded.substr(forwarded.find_last_of(", ") + 1).c_str(), &client) != 1)
		return -1;
	const std::string answer = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
							   "Sec-WebSocket-Accept: " +
							   AcceptFor(key) + "\r\n\r\n";
	Request.clear();
	return cTcpTransport().Send(fd, answer.data(), (int)answer.size()) ? 1 : -1;
}

bool cWebSocketTransport::SendFrame(int fd, unsigned char opcode, const char* data, int size)
{
	std::string frame(1, (char)(0x80 | opcode)); // a whole message
	const int lengthBytes = size < 126 ? 0 : size < 65536 ? 2
														  : 8;
	frame += (char)(lengthBytes == 0 ? size : lengthBytes == 2 ? 126
															   : 127);
	for (int i = lengthBytes - 1; i >= 0; --i)
		frame += (char)((uint64_t)size >> (8 * i));
	frame.append(data, size);
	return cTcpTransport().Send(fd, frame.data(), (int)frame.size());
}

bool cWebSocketTransport::Send(int fd, const char* data, int size)
{
	return SendFrame(fd, BINARY, data, size);
}

// Header holds a whole frame header
bool cWebSocketTransport::ParseHeader()
{
	const unsigned char first = (unsigned char)Header[0], length = (unsigned char)Header[1] & 0x7F;
	const int opcode = first & 0x0F;
	const bool control = opcode >= CLOSE;
	Remaining = length;
	if (length == 126)
		Remaining = (unsigned char)Header[2] << 8 | (unsigned char)Header[3];
	else if (length == 127)
	{
		uint64_t size = 0;
		for (int i = 0; i < 8; ++i)
			size = size << 8 | (unsigned char)Header[2 + i];
		if (size > MAX_FRAME)
			return false;
		Remaining = (unsigned int)size;
	}
	memcpy(Mask, Header.data() + Header.size() - 4, 4);
	Offset = 0;
	isPing = opcode == PING;
	isPong = opcode == PONG;
	Ping.clear();
	return !(first & 0x70) && (opcode == CONTINUATION || opcode == BINARY || isPing || isPong) &&
		   (!control || ((first & 0x80) && length < 126));
}

int cWebSocketTransport::Receive(int fd, char* buffer, int size)
{
	if (isEnded)
		return -1;
	const int got = (int)recv(fd, buffer, size, 0);
	if (got <= 0)
		return got;
	int out = 0; // the stream's bytes move to the front of the buffer
	for (int i = 0; i < got && !isEnded; ++i)
	{
		if (!inPayload)
		{
			Header += buffer[i];
			if (Header.size() < 2)
				continue;
			const unsigned char second = (unsigned char)Header[1];
			if (!(second & 0x80))
			{
				isEnded = true; // a client must mask
				continue;
			}
			const size_t want = 6 + ((second & 0x7F) == 126 ? 2 : (second & 0x7F) == 127 ? 8
																						 : 0);
			if (Header.size() < want)
				continue;
			if (!ParseHeader())
			{
				isEnded = true; // a close too: the caller closes the socket
				continue;
			}
			Header.clear();
			inPayload = true;
		}
		else
		{
			const char byte = (char)(buffer[i] ^ Mask[Offset++ % 4]);
			--Remaining;
			if (isPing)
				Ping += byte;
			else if (!isPong)
				buffer[out++] = byte;
		}
		if (inPayload && Remaining == 0)
		{
			inPayload = false;
			// A client that sends pings and reads nothing gets no more answers: send would wait for it
			if (isPing && isReady(fd, true) && !SendFrame(fd, PONG, Ping.data(), (int)Ping.size()))
				return -1;
		}
	}
	return out > 0 ? out : isEnded ? -1
								   : NOTHING;
}
