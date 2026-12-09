// ROBO-281: the user folder moves from BaboViolent2/bv2 to RoboViolence. One-time copy, second start, art pack
// version, failed copy, old folder unchanged, BV2_PREF_DIR.
#include "Paths.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

namespace fs = std::filesystem;

static void setEnv(const char* name, const std::string& value)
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

static void write(const fs::path& file, const std::string& text)
{
	fs::create_directories(file.parent_path());
	std::ofstream(file, std::ios::binary) << text;
}

static std::string read(const fs::path& file)
{
	std::ifstream in(file, std::ios::binary);
	return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// Every file under dir with its content
static std::map<std::string, std::string> snapshot(const fs::path& dir)
{
	std::map<std::string, std::string> files;
	for (const fs::directory_entry& e : fs::recursive_directory_iterator(dir))
		if (e.is_regular_file())
			files[fs::relative(e.path(), dir).generic_string()] = read(e.path());
	return files;
}

// The old layout of builds up to v0.0.6
static void oldLayout(const fs::path& old, const std::string& artVersion)
{
	write(old / "bv2" / "bv2.cfg", "cl_name \"Piotr\"\nk_menuAccess 1\n");
	write(old / "bv2" / "bv2.db", "db");
	write(old / "bv2" / "maps" / "Mine.bvm", "map");
	write(old / "bv2" / "art-download-off", "off");
	write(old / "robo_art" / "VERSION", artVersion + "\n");
	write(old / "robo_art" / "main" / "pack.tsv", "id\n");
	write(old / "original" / "main" / "textures" / "a.tga", "x");
}

int main(int argc, char** argv)
{
	int failures = 0;
	auto check = [&](bool ok, const char* what)
	{ if (!ok) std::printf("FAIL %s\n", what), ++failures; };
	if (argc < 2)
	{
		std::printf("usage: test_user_folder <scratch dir>\n");
		return 2;
	}
	const fs::path base = fs::absolute(fs::path(argv[1]) / "user_folder");
	fs::remove_all(base);

	// A temporary home on every OS
	const fs::path home = base / "home";
#ifdef _WIN32
	const fs::path root = base / "roaming", artRoot = base / "local";
	setEnv("APPDATA", root.string());
	setEnv("LOCALAPPDATA", artRoot.string());
#elif defined(__APPLE__)
	const fs::path root = home / "Library" / "Application Support", artRoot = root;
#else
	const fs::path root = base / "xdg", artRoot = root;
	setEnv("XDG_DATA_HOME", root.string());
#endif
	setEnv("HOME", home.string());
	setEnv("BV2_PREF_DIR", "");
	setEnv("BV2_DATA_DIR", "");
	fs::create_directories(home);

	const fs::path old = root / "BaboViolent2", fresh = root / "RoboViolence", art = artRoot / "RoboViolence" / "assets";
	oldLayout(old, "7");
	const std::map<std::string, std::string> before = snapshot(old);

	// First start: the old folder is copied, the config and database renamed, the art pack of this build copied
	bv2::pathsInit(argv[0], "7");
	check(bv2::prefDir() == fresh.generic_string() + "/", "the user folder is RoboViolence");
	check(bv2::artPackDir() == art.generic_string(), "the art pack is in assets/");
	check(read(fresh / "roboviolence.cfg") == before.at("bv2/bv2.cfg"), "bv2.cfg copied as roboviolence.cfg");
	check(bv2::configFile() == (fresh / "roboviolence.cfg").generic_string(), "configFile is roboviolence.cfg");
	check(read(fresh / "roboviolence.db") == "db", "bv2.db copied as roboviolence.db");
	check(!fs::exists(fresh / "bv2.cfg") && !fs::exists(fresh / "bv2.db"), "no old names in the new folder");
	check(read(fresh / "maps" / "Mine.bvm") == "map" && fs::exists(fresh / "art-download-off"), "the other files copied");
	check(read(fresh / "migrated-from.txt").find((old / "bv2").generic_string()) == 0, "migrated-from.txt names the old folder");
	check(read(art / "VERSION") == "7\n" && fs::exists(art / "main" / "pack.tsv"), "the art pack of this build copied");
	check(!fs::exists(fresh / "original") && !fs::exists(art.parent_path() / "original"), "original/ is not copied");
	check(!fs::exists(fresh.generic_string() + ".partial") && !fs::exists(art.generic_string() + ".partial"), "no .partial left");
	check(snapshot(old) == before, "the old folder is unchanged");
	check(read(fresh / "migration.log").find("user folder: copied") == 0, "the log line is in migration.log");

	// Second start does nothing
	write(fresh / "roboviolence.cfg", "cl_name \"New\"\n");
	write(old / "bv2" / "bv2.cfg", "cl_name \"Older build\"\n");
	bv2::pathsInit(argv[0], "7");
	check(read(fresh / "roboviolence.cfg") == "cl_name \"New\"\n", "the second start copies nothing");
	write(old / "bv2" / "bv2.cfg", before.at("bv2/bv2.cfg"));

	// An art pack of another version is not copied: the art downloads fresh
	{
		const fs::path other = base / "other";
		oldLayout(other / "BaboViolent2", "6");
		const std::string note = bv2::migrateUserFolder((other / "BaboViolent2" / "bv2").generic_string(),
														(other / "BaboViolent2" / "robo_art").generic_string(),
														(other / "RoboViolence").generic_string(),
														(other / "RoboViolence" / "assets").generic_string(), "7");
		check(note.find("copied") != std::string::npos, "the folder is copied");
		check(fs::exists(other / "RoboViolence" / "roboviolence.cfg"), "with an old art pack the config is copied");
		check(!fs::exists(other / "RoboViolence" / "assets"), "an art pack of another version is not copied");
	}

	// A failed copy leaves no half-filled folder and the old one unchanged
	{
		const fs::path broken = base / "broken";
		oldLayout(broken / "BaboViolent2", "7");
		write(broken / "BaboViolent2" / "bv2" / "roboviolence.cfg" / "blocks-the-rename", "x"); // the rename can't replace a folder
		const std::map<std::string, std::string> brokenBefore = snapshot(broken / "BaboViolent2");
		const std::string note = bv2::migrateUserFolder((broken / "BaboViolent2" / "bv2").generic_string(),
														(broken / "BaboViolent2" / "robo_art").generic_string(),
														(broken / "RoboViolence").generic_string(),
														(broken / "RoboViolence" / "assets").generic_string(), "7");
		check(note.find("could not copy") != std::string::npos, "a failed copy says so");
		check(!fs::exists(broken / "RoboViolence") && !fs::exists(broken / "RoboViolence.partial"), "a failed copy leaves nothing");
		check(snapshot(broken / "BaboViolent2") == brokenBefore, "a failed copy leaves the old folder unchanged");
	}

	// BV2_PREF_DIR: no migration, the art pack inside it, an old bv2.cfg there still read (servers' volumes)
	{
		fs::remove_all(fresh);
		fs::remove_all(art.parent_path());
		const fs::path over = base / "override";
		write(over / "bv2.cfg", "sv_maxPlayer 12\n");
		setEnv("BV2_PREF_DIR", over.string());
		bv2::pathsInit(argv[0], "7");
		check(!fs::exists(fresh) && !fs::exists(art), "with BV2_PREF_DIR nothing is migrated");
		check(bv2::artPackDir() == (over / "assets").generic_string(), "with BV2_PREF_DIR the art pack is <override>/assets");
		check(read(over / "roboviolence.cfg") == "sv_maxPlayer 12\n" && fs::exists(over / "bv2.cfg"),
			  "an old bv2.cfg in the pref dir is copied to roboviolence.cfg");
		setEnv("BV2_PREF_DIR", "");
	}
	check(snapshot(old) == before, "the old folder is unchanged at the end");

	if (failures == 0)
		std::printf("test_user_folder: OK\n");
	return failures == 0 ? 0 : 1;
}
