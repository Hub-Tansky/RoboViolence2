// Phase C step 1 (ADR 0016): package root vs data root, contentFile; BV2_DATA_DIR takes only a pack with main/pack.tsv
// (ADR ROBO-278).
#include "Paths.h"
#include "dksvar.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static void setEnv(const char * name, const std::string & value)
{
#ifdef _WIN32
	_putenv_s(name, value.c_str());
#else
	if (value.empty())
		unsetenv(name);
	else
		setenv(name, value.c_str(), 1);
#endif
}

static void touch(const fs::path & file)
{
	fs::create_directories(file.parent_path());
	std::ofstream(file) << "x\n";
}

class Sink : public CStringInterface
{
public:
	void updateString(CString * string, char * newValue) override
	{
		if (string)
			*string = CString("%s", newValue);
	}
};

static const char* const PACK_HEADER = "id\tfile\ttype\tformat\tauthor\ttool\tlicence\tsource\n";

static void writePack(const fs::path& pack, const std::string& text)
{
	fs::create_directories(pack / "main");
	std::ofstream(pack / "main" / "pack.tsv", std::ios::binary) << text;
}

static std::string root(const fs::path & dir) { return fs::weakly_canonical(dir).generic_string() + "/"; }

int main(int argc, char ** argv)
{
	int failures = 0;
	auto check = [&](bool ok, const char * what) { if (!ok) std::printf("FAIL %s\n", what), ++failures; };
	if (argc < 2) { std::printf("usage: test_paths <scratch dir>\n"); return 2; }
	const fs::path base = fs::absolute(fs::path(argv[1]) / "paths");
	fs::remove_all(base);

	// The package holds the repo's content; a pack (main/pack.tsv) elsewhere can be the data root through BV2_DATA_DIR
	const fs::path pkg = base / "pkg", home = base / "home";
	const fs::path content = base / "my-pack", bv2data = home / "Downloads" / "BaboViolent2-master" / "BaboViolent2" / "Content";
	touch(pkg / "main" / "LaunchScript" / "CTF.cfg");
	touch(pkg / "main" / "languages" / "en.lang");
	writePack(content, PACK_HEADER);
	touch(content / "main" / "LaunchScript" / "TDM.cfg");
	touch(content / "main" / "textures" / "a.tga");
	touch(bv2data / "main" / "textures" / "a.tga"); // BV2 data: no pack.tsv
	setEnv("BV2_PREF_DIR", (base / "pref").string());
	setEnv("HOME", home.string());
	setEnv("BV2_DATA_DIR", "");
	touch(base / "pref" / "data-dir.txt"); // ADR 0042's saved BV2 folder: ignored with a log line
	touch(base / "pref" / "original" / "main" / "textures" / "x.tga"); // ADR 0040's download: never deleted
	fs::create_directories(pkg / "config" / "local");
	std::ofstream(pkg / "config" / "local" / "test.cfg") << "test_local 5\n\n";

	fs::current_path(pkg);
	check(bv2::pathsInit(argv[0]), "pathsInit finds the package");
	check(bv2::packageRoot() == root(pkg) && bv2::dataRoot() == root(pkg), "without BV2_DATA_DIR the data root is the package");

	check(bv2::setDataRoot(root(content)) && bv2::dataRoot() == root(content), "setDataRoot");
	check(fs::equivalent(fs::current_path(), content), "setDataRoot changes into it");
	check(bv2::contentFile("main/LaunchScript/CTF.cfg") == root(pkg) + "main/LaunchScript/CTF.cfg", "launch script from the package");
	check(bv2::contentFile("main/textures/a.tga") == "main/textures/a.tga", "assets from the data root");
	check(bv2::contentFile("main/LaunchScript/TDM.cfg") == "main/LaunchScript/TDM.cfg", "a script only the data has");
	check(bv2::contentFile("main/languages/en.lang") == root(pkg) + "main/languages/en.lang", "saved languageFile resolves to the package");

	setEnv("USERPROFILE", home.string()); // Windows
	check(bv2::expandHome("~/x.po") == home.string() + "/x.po", "a leading ~/ is the home folder");
	check(bv2::expandHome("a~/x.po") == "a~/x.po", "~ elsewhere stays");

	// config/local beside the package still applies when the data root is the player's
	Sink sink;
	dksvarInit(&sink);
	int local = 1;
	dksvarRegister(CString("test_local [int : (default 1)]"), &local, 0, 100, 0, true);
	int shipped = 1;
	dksvarRegister(CString("test_shipped [int : (default 1)]"), &shipped, 0, 100, 0, true);
	std::ofstream(pkg / "main" / "bv2.example.cfg") << "test_shipped 5\n\n";
	// ADR 0028: the built-in master wins over an old bv2.cfg that saved cl_masterServers "", and is never saved
	CString masters("master.example.invalid:10207");
	dksvarRegister(CString("cl_masterServers [string : (default master.example.invalid:10207)]"), &masters, true);
	setEnv("BV2_MASTER_SERVERS", "");
	fs::create_directories(fs::path(bv2::configFile()).parent_path());
	std::ofstream(bv2::configFile()) << "cl_masterServers \"\"\n\n";
	const char * args[1] = { argv[0] };
	bv2::loadConfigLayers(1, args);
	check(local == 5, "config/local beside the package");
	check(shipped == 5, "the shipped defaults load under their old name bv2.example.cfg (ROBO-060)");
	check(masters == CString("master.example.invalid:10207"), "bv2.cfg cannot pin the master list");
	dksvarSaveConfig((char *)bv2::configFile().c_str());
	{
		std::ifstream in(bv2::configFile());
		std::string saved((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		check(saved.find("cl_masterServers") == std::string::npos, "the master list is not saved");
	}
	setEnv("BV2_MASTER_SERVERS", "127.0.0.1:10207");
	bv2::loadConfigLayers(1, args);
	check(masters == CString("127.0.0.1:10207"), "BV2_MASTER_SERVERS overrides the built-in master");
	setEnv("BV2_MASTER_SERVERS", "none");
	bv2::loadConfigLayers(1, args);
	check(bv2::parseHostPorts(masters.s).empty(), "BV2_MASTER_SERVERS=none turns the master list off");
	setEnv("BV2_MASTER_SERVERS", "");
	CString adminUser("");
	dksvarRegister(CString("zsv_adminUser [string : \"\""), &adminUser, true);
	setEnv("BV2_ADMIN_USER", "boss");
	bv2::loadConfigLayers(1, args);
	check(adminUser == CString("boss"), "BV2_ADMIN_USER sets the in-game admin login name");
	dksvarSaveConfig((char*)bv2::configFile().c_str());
	{
		std::ifstream in(bv2::configFile());
		std::string saved((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		check(saved.find("boss") == std::string::npos, "BV2_ADMIN_USER is not saved");
	}
	setEnv("BV2_ADMIN_USER", "");
	std::ofstream(pkg / "main" / "roboviolence.defaults.cfg") << "test_shipped 6\n\n";
	fs::remove(bv2::configFile());
	bv2::loadConfigLayers(1, args);
	check(shipped == 6, "roboviolence.defaults.cfg wins over the old name");
	check(bv2::parseHostPorts("none,127.0.0.1:10207").size() == 1, "a none entry beside a master is skipped");
	std::vector<bv2::HostPort> hp = bv2::parseHostPorts("master.roboviolence.com:10207, other.invalid");
	check(hp.size() == 2 && hp[0].host == "master.roboviolence.com" && hp[0].port == 10207 && hp[1].port == 11112,
		"host:port list");
	for (const char* typed : {"203.0.113.42:3334", "203.0.113.42 3334", " 203.0.113.42: 3334 "}) // ROBO-468
	{
		const bv2::HostPort server = bv2::parseServerAddress(typed, 3333);
		check(server.host == "203.0.113.42" && server.port == 3334, "Direct connect takes the port after a colon or a space");
	}
	for (const char* typed : {"203.0.113.42", "203.0.113.42:"})
	{
		const bv2::HostPort server = bv2::parseServerAddress(typed, 3333);
		check(server.host == "203.0.113.42" && server.port == 3333, "Direct connect without a port uses the default one");
	}

	setEnv("BV2_DATA_DIR", (content / "main").string());
	fs::current_path(pkg);
	check(bv2::pathsInit(argv[0]) && bv2::dataRoot() == root(content) && bv2::packageRoot() == root(pkg), "BV2_DATA_DIR keeps the package root");
	setEnv("BV2_DATA_DIR", content.string());
	fs::current_path(pkg); // the package is found through the working directory
	check(bv2::pathsInit(argv[0]) && bv2::dataRoot() == root(content), "BV2_DATA_DIR names the pack folder");
	setEnv("BV2_DATA_DIR", bv2data.string());
	fs::current_path(pkg);
	check(bv2::pathsInit(argv[0]) && bv2::dataRoot() == root(pkg), "BV2 data (no main/pack.tsv) is refused: the package");
	setEnv("BV2_DATA_DIR", (base / "nowhere").string());
	fs::current_path(pkg);
	check(bv2::pathsInit(argv[0]) && bv2::dataRoot() == root(pkg), "invalid BV2_DATA_DIR falls back to the package");

	// ROBO-280: --pack beats BV2_DATA_DIR; a name is looked up in <pref>/packs/; the rules of tools/check-pack.py
	const fs::path named = base / "pref" / "packs" / "xmas";
	const std::string row = "textures/a\ta.png\ttexture\t\tme\t\tCC0-1.0\t\n";
	touch(named / "main" / "a.png");
	const auto start = [&](const std::string& text)
	{
		writePack(named, text);
		fs::current_path(pkg); // the package is found through the working directory
		bv2::pathsInit(argv[0], "7", "xmas"); // an art version: the client
		return bv2::dataRoot() == root(named) && bv2::packRefusal().empty();
	};
	setEnv("BV2_DATA_DIR", content.string());
	check(start(PACK_HEADER + row), "--pack takes a name in the user folder's packs/");
	check(start(PACK_HEADER + std::string("b\ta.png\tvideo\t\tme\t\tCC0-1.0\t\n")), "a pack may hold a video (ROBO-466)");
	for (const std::string& bad : {std::string(), std::string("id\tfile\n"), PACK_HEADER + row + row, PACK_HEADER + row + "x\ty\n",
								   PACK_HEADER + std::string("b\tmissing.png\ttexture\t\tme\t\tCC0-1.0\t\n"),
								   PACK_HEADER + std::string("b\t../a.png\ttexture\t\tme\t\tCC0-1.0\t\n"),
								   PACK_HEADER + std::string("b\ta.png\tmovie\t\tme\t\tCC0-1.0\t\n"),
								   PACK_HEADER + std::string("b\ta.png\ttexture\t\t\t\tCC0-1.0\t\n")})
		check(!start(bad) && bv2::dataRoot() == root(pkg) && !bv2::packRefusal().empty(), ("refused pack: " + bad).c_str());
	fs::current_path(pkg);
	check(bv2::pathsInit(argv[0], "", "xmas") && bv2::dataRoot() == root(named), "a server keeps a pack with a bad row, for its maps");
	check(fs::exists(base / "pref" / "data-dir.txt"), "the old data-dir.txt is left in place");
	check(fs::exists(base / "pref" / "original" / "main" / "textures" / "x.tga"), "the old original/ folder is left in place");

	// Map names: one rule for the editor, the Host list and the server's map request (Q-S6)
	for (const char * ok : {"TEst", "TEst 1", "CTF-Daivuk", "a_b", "123456789012345", "CONSOLE", "COM0", "LPT10"})
		check(bv2::isMapName(ok), ok);
	for (const char * bad : {"", " a", "a ", " ", "../bv2.cfg", "a.b", "a/b", "a\\b", "C:x", "Bob's map", "map(2)", "\xc3\xa9t\xc3\xa9",
	                         "1234567890123456", "CON", "con", "Nul", "PRN", "AUX", "COM1", "com9", "LPT1", "lpt9"})
		check(!bv2::isMapName(bad), (std::string("refused: '") + bad + "'").c_str());
	touch(pkg / "main" / "maps" / "CTF-A.bvm");
	touch(base / "pref" / "maps" / "TEst 1.bvm");
	touch(base / "pref" / "maps" / "Bob's map.bvm");
	touch(base / "pref" / "maps" / "notes.txt");
	fs::current_path(pkg);
	check(bv2::listMapNames() == std::vector<std::string>{"CTF-A", "TEst 1"}, "listMapNames: both folders, valid names only");

	// The game's own maps (content/maps in the package) stay listed and readable when BV2_DATA_DIR picks a pack
	touch(content / "main" / "maps" / "CTF-Alert.bvm");
	touch(content / "main" / "maps" / "CTF-Both.bvm");
	touch(pkg / "main" / "maps" / "CTF-Both.bvm");
	setEnv("BV2_DATA_DIR", content.string());
	fs::current_path(pkg);
	check(bv2::pathsInit(argv[0]) && bv2::dataRoot() == root(content), "BV2_DATA_DIR for the map lookup");
	check(bv2::listMapNames() == std::vector<std::string>{"CTF-A", "CTF-Alert", "CTF-Both", "TEst 1"}, "listMapNames: data, pref and package maps");
	check(bv2::mapFileForRead("CTF-A") == root(pkg) + "main/maps/CTF-A.bvm", "a package map is read from the package");
	check(bv2::mapFileForRead("CTF-Alert") == "main/maps/CTF-Alert.bvm", "a data map is read from the data root");
	check(bv2::mapFileForRead("CTF-Both") == "main/maps/CTF-Both.bvm", "the data root wins over the package");
	check(bv2::mapFileForRead("TEst 1") == bv2::prefDir() + "maps/TEst 1.bvm", "the pref dir wins over both");
	check(bv2::mapFileForRead("Nope") == "main/maps/Nope.bvm", "a missing map keeps the data-root path");
	setEnv("BV2_DATA_DIR", "");
	fs::current_path(pkg); // Windows can't remove the working directory

	// ROBO-261: the build's packs/ sits beside the real folder of the package's main/
	{
		const fs::path runtime = base / "runtime", bundle = base / "app" / "Resources";
		touch(runtime / "main" / "pack.tsv");
		check(bv2::buildPacksDir(root(runtime)).empty(), "no packs/ folder: no build packs");
		check(bv2::buildPacksDir("").empty(), "no package root: no build packs");
		fs::create_directories(runtime / "packs" / "original");
		check(bv2::buildPacksDir(root(runtime)) == root(runtime / "packs"), "packs/ beside main/");
		std::error_code ec;
		fs::create_directories(bundle);
		fs::create_directory_symlink(runtime / "main", bundle / "main", ec);
		if (!ec) // Windows without symlink rights skips this part
			check(bv2::buildPacksDir(root(bundle)) == fs::canonical(runtime / "packs").generic_string() + "/",
				  "the macOS development bundle finds the build tree's packs through its main/ link");
	}

	// ROBO-398: P and L screenshots go to the OS's folder, else to the user folder
	{
		const std::string pictures = (base / "Pictures" / "Screenshots").generic_string() + "/";
		const std::string own = pictures + "RoboViolence/a.png", fallback = bv2::prefDir() + "screenshots/a.png";
		std::vector<std::string> tried;
		const auto write = [&](const std::string& path)
		{ tried.push_back(path); return std::ofstream(path).put('x').good(); };
		check(bv2::saveScreenshot(pictures, "a.png", write) == fallback, "BV2_PREF_DIR keeps screenshots in the user folder");
		setEnv("BV2_PREF_DIR", "");
		check(bv2::saveScreenshot(pictures, "a.png", write) == own && fs::exists(own), "saved in the OS's folder, created when missing");
		check(bv2::saveScreenshot("", "a.png", write) == fallback, "no OS folder: the user folder");
		touch(base / "blocked");
		tried.clear();
		check(bv2::saveScreenshot((base / "blocked").generic_string(), "a.png", write) == fallback && tried.size() == 2,
			  "a failed write falls back to the user folder");
		check(bv2::saveScreenshot(pictures, "a.png", [](const std::string&)
								  { return false; })
				  .empty(),
			  "no folder takes it: no path");
		setEnv("BV2_PREF_DIR", (base / "pref").string());
	}

	if (!failures) std::printf("ok: paths\n");
	return failures ? 1 : 0;
}
