// What carries the server's byte stream to one client (ROBO-017, ADR ROBO-017). The batches in the stream are the same
// on every transport. The socket belongs to the caller.
#ifndef BB_CTRANSPORT_H
#define BB_CTRANSPORT_H

#include <string>

struct in_addr;

class cTransport
{
public:
	static const int NOTHING = -2; // Receive: only transport data arrived, the connection is fine

	virtual ~cTransport() {}
	// Before the first Send, called until it isn't 0: 1 the stream is open, 0 not yet, -1 refused. A proxy's word for
	// the client's address replaces the one given (ADR ROBO-426)
	virtual int Open(int, in_addr&) { return 1; }
	// All of the bytes; false when the connection is gone
	virtual bool Send(int fd, const char* data, int size) = 0;
	// Once the socket is readable: how many bytes of the stream it put in buffer, 0 or -1 when the connection is gone,
	// or NOTHING
	virtual int Receive(int fd, char* buffer, int size) = 0;
	// Receive has an end to report that the socket doesn't show
	virtual bool HasEnded() const { return false; }
};

class cTcpTransport : public cTransport
{
public:
	bool Send(int fd, const char* data, int size) override;
	int Receive(int fd, char* buffer, int size) override;
};

// The server side of RFC 6455, for browsers. The stream travels in binary messages whose borders mean nothing.
class cWebSocketTransport : public cTransport
{
public:
	int Open(int fd, in_addr& client) override;
	bool Send(int fd, const char* data, int size) override;
	int Receive(int fd, char* buffer, int size) override;
	bool HasEnded() const override { return isEnded; }

	// The Sec-WebSocket-Accept value for a client's key
	static std::string AcceptFor(const std::string& key);

private:
	std::string Request; // the HTTP request so far
	std::string Header; // of the frame being read
	std::string Ping; // payload of a ping being read
	unsigned int Remaining = 0, Offset = 0; // payload bytes of the frame still to come, and already read
	unsigned char Mask[4] = {};
	bool isPing = false, isPong = false, inPayload = false, isEnded = false;

	bool SendFrame(int fd, unsigned char opcode, const char* data, int size);
	bool ParseHeader(); // false: a frame no browser sends
};

#endif
