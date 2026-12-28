// dksvar: layered config order, transient values never saved, secrets masked.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "dksvar.h"

static int failures = 0;

#define CHECK(cond)                                                    \
	do                                                                 \
	{                                                                  \
		if (!(cond))                                                   \
		{                                                              \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                                \
		}                                                              \
	} while (0)

class Sink : public CStringInterface
{
public:
	std::string last;
	void updateString(CString * string, char * newValue) override
	{
		last = newValue;
		if (string)
			*string = CString("%s", newValue);
	}
};

static void write(const std::string & path, const std::string & text)
{
	std::ofstream f(path.c_str());
	f << text;
}

static std::string slurp(const std::string & path)
{
	std::ifstream f(path.c_str());
	return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

int main(int argc, char ** argv)
{
	if (argc < 2)
	{
		std::printf("usage: test_config <scratch dir>\n");
		return 2;
	}
	std::string dir = argv[1];
	Sink sink;
	dksvarInit(&sink);

	int level = 1;
	int kept = 1;
	CString adminPass("none");
	CString masters("");
	dksvarRegister(CString("test_level [int : (default 1)]"), &level, 0, 100, 0, true);
	dksvarRegister(CString("test_kept [int : (default 1)]"), &kept, 0, 100, 0, true);
	dksvarRegister(CString("test_adminPass [string : (default none)]"), &adminPass, true);
	dksvarRegister(CString("test_masters [string : (default empty)]"), &masters, true);

	// Names carry a help suffix, as in GameVar.cpp. Entries are blank-line separated, as dksvarSaveConfig writes them.
	// Later layers override earlier ones.
	std::string base = dir + "/base.cfg", user = dir + "/user.cfg", local = dir + "/local.cfg", saved = dir + "/saved.cfg";
	write(base, "test_level 10\n\ntest_kept 7\n\n");
	write(user, "test_level 20\n\n");
	write(local, "test_level 30\n\ntest_masters \"example.invalid:1\"\n\ntest_adminPass \"hunter2\"\n");
	dksvarLoadConfig((char *)base.c_str());
	CHECK(level == 10);
	dksvarLoadConfig((char *)user.c_str());
	CHECK(level == 20);

	// Transient layers apply but are not written back.
	dksvarLoadConfigTransient((char *)local.c_str());
	CHECK(level == 30);
	CHECK(masters == CString("example.invalid:1"));
	CHECK(dksvarSetTransient("test_masters", "other.invalid:2"));
	CHECK(masters == CString("other.invalid:2"));
	CHECK(!dksvarSetTransient("no_such_variable", "x"));
	CHECK(dksvarGetValue("test_masters") == CString("other.invalid:2")); // no config-file quotes
	CHECK(dksvarGetValue("test_level") == CString("30"));
	CHECK(dksvarGetValue("no_such_variable") == CString(""));

	dksvarSaveConfig((char *)saved.c_str());
	std::string out = slurp(saved);
	CHECK(kept == 7);
	CHECK(out.find("test_kept 7") != std::string::npos);
	CHECK(out.find("test_level") == std::string::npos);
	CHECK(out.find("example.invalid") == std::string::npos);
	CHECK(out.find("other.invalid") == std::string::npos);
	CHECK(out.find("hunter2") == std::string::npos);

	// Secrets are masked when a variable is echoed.
	CHECK(dksvarIsSecret("test_adminPass"));
	CHECK(!dksvarIsSecret("test_level"));
	sink.last.clear();
	CString echoed;
	dksvarGetFormatedVar((char *)"test_adminPass", &echoed);
	CHECK(sink.last.find("hunter2") == std::string::npos);
	CHECK(sink.last.find("***") != std::string::npos);

	// R17: a name longer than the 256-byte buffer is cut, not written past it (ASan builds report the overflow)
	std::string longName = dir + "/long.cfg";
	write(longName, std::string(400, 'x') + " 1\n\ntest_kept 9\n\n");
	dksvarLoadConfig((char *)longName.c_str());
	CHECK(kept == 9);

	// ROBO-414: a float keeps its value when the new one is not a finite number, and the lines after it still load
	float speed = 1.0f;
	dksvarRegister(CString("test_speed [float : (default 1)]"), &speed, 0.0f, 10.0f, LIMIT_MIN | LIMIT_MAX, true);
	float free = 1.0f;
	dksvarRegister(CString("test_free [float : (default 1)]"), &free, 0.0f, 0.0f, 0, true);
	const std::string notFinite = dir + "/not-finite.cfg";
	for (const char* bad : {"nan", "-nan", "inf", "-inf", "1e999"})
	{
		speed = free = 2.5f;
		kept = 0;
		for (const char* name : {"test_speed", "test_free"})
		{
			std::string command = std::string("set ") + name + " " + bad;
			CHECK(dksvarCommand(&command[0]) == CR_INVALIDARGS);
		}
		CHECK(speed == 2.5f && free == 2.5f);
		write(notFinite, std::string("test_speed ") + bad + "\n\ntest_free " + bad + "\n\ntest_kept 9\n\n");
		dksvarLoadConfig((char*)notFinite.c_str());
		CHECK(speed == 2.5f && free == 2.5f && kept == 9);
	}
	write(notFinite, "test_speed 3.5\n\ntest_free -1e3\n\n");
	dksvarLoadConfig((char*)notFinite.c_str());
	CHECK(speed == 3.5f && free == -1000.0f);

	if (failures == 0)
		std::printf("ok: config layering, transient, secrets\n");
	return failures ? 1 : 0;
}
