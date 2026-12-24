// ROBO-383: with only loopback up (a computer that is offline), bb_getMyIP returns an address, not null. This program's
// own ioctl replaces libc's and lists one interface, so the test needs no network namespace. Linux only.
#include "baboNet.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/ioctl.h>

extern "C" int ioctl(int, unsigned long request, ...) noexcept
{
	va_list args;
	va_start(args, request);
	void* arg = va_arg(args, void*);
	va_end(args);
	if (request == SIOCGIFCONF)
	{
		ifconf* list = static_cast<ifconf*>(arg);
		ifreq lo{};
		std::strcpy(lo.ifr_name, "lo");
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		std::memcpy(&lo.ifr_addr, &address, sizeof(address));
		std::memcpy(list->ifc_req, &lo, sizeof(lo));
		list->ifc_len = sizeof(lo);
	}
	return 0; // SIOCGIFFLAGS: the interface has flags
}

int main()
{
	const char* ip = bb_getMyIP();
	if (!ip || std::strcmp(ip, "127.0.0.1") != 0)
	{
		std::printf("FAIL: offline, bb_getMyIP returned %s\n", ip ? ip : "null");
		return 1;
	}
	std::printf("ok: offline, bb_getMyIP returned %s\n", ip);
	return 0;
}
