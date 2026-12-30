/*
	Copyright 2012 bitHeads inc.

	This file is part of the BaboViolent 2 source code.

	The BaboViolent 2 source code is free software: you can redistribute it and/or 
	modify it under the terms of the GNU General Public License as published by the 
	Free Software Foundation, either version 3 of the License, or (at your option) 
	any later version.

	The BaboViolent 2 source code is distributed in the hope that it will be useful, 
	but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or 
	FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

	You should have received a copy of the GNU General Public License along with the 
	BaboViolent 2 source code. If not, see http://www.gnu.org/licenses/.
*/

#include "Paths.h"

#include "platform.h"
#include <sqlite3.h>

#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

#ifdef BV2_PLATFORM_WINDOWS
	#include <windows.h>
#elif defined(BV2_PLATFORM_MACOS)
	#include <mach-o/dyld.h>
#else
	#include <unistd.h>
#endif

#include "dksvar.h"

namespace fs = std::filesystem;

namespace
{
	std::string g_dataRoot;
	std::string g_packageRoot;
	std::string g_prefDir;
	std::string g_packRefusal;

	std::string getEnv(const char * name)
	{
		const char * v = std::getenv(name);
		return v ? std::string(v) : std::string();
	}

	std::string exeDir(const char * argv0)
	{
		std::error_code ec;
#ifdef BV2_PLATFORM_WINDOWS
		wchar_t buf[4096];
		DWORD n = GetModuleFileNameW(NULL, buf, 4096);
		if (n > 0 && n < 4096)
			return fs::path(buf).parent_path().generic_u8string().c_str();
#elif defined(BV2_PLATFORM_MACOS)
		char buf[4096];
		uint32_t size = sizeof(buf);
		if (_NSGetExecutablePath(buf, &size) == 0)
			return fs::weakly_canonical(fs::path(buf), ec).parent_path().string();
#else
		char buf[4096];
		ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
		if (n > 0)
		{
			buf[n] = 0;
			return fs::path(buf).parent_path().string();
		}
#endif
		if (argv0 && argv0[0])
			return fs::weakly_canonical(fs::path(argv0), ec).parent_path().string();
		return std::string();
	}

	bool hasMain(const fs::path & dir)
	{
		std::error_code ec;
		return !dir.empty() && fs::is_directory(dir / "main", ec);
	}

	// The folder holding main/pack.tsv (an asset pack, ADR 0065) at dir or at its parent when dir is main/; "" when
	// none. A folder without one, such as the original BV2 data, is refused (ADR ROBO-278).
	fs::path findPack(const std::string& dir)
	{
		if (dir.empty())
			return fs::path();
		fs::path p(dir);
		if (p.filename().empty())
			p = p.parent_path(); // trailing slash
		if (p.filename() == "main")
			p = p.parent_path();
		std::error_code ec;
		return fs::is_regular_file(p / "main" / "pack.tsv", ec) ? p : fs::path();
	}

	// Why tools/check-pack.py (without --base) fails the pack's main/pack.tsv, "" when it passes (ROBO-280)
	std::string packProblem(const fs::path& pack)
	{
		std::ifstream in(pack / "main" / "pack.tsv");
		std::vector<std::string> header;
		std::set<std::string> ids;
		std::string line;
		const auto blank = [](const std::string& s)
		{ return s.find_first_not_of(" \t\r") == std::string::npos; };
		const auto outside = [](const std::string& path)
		{ return path[0] == '/' || path.find_first_of(":\\") != std::string::npos ||
				 ("/" + path + "/").find("/../") != std::string::npos; };
		for (int n = 1; std::getline(in, line); ++n)
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (blank(line) || line[0] == '#')
				continue;
			const std::string at = "pack.tsv line " + std::to_string(n) + ": ";
			std::vector<std::string> cols(1);
			for (char c : line)
				if (c == '\t')
					cols.emplace_back();
				else
					cols.back() += c;
			if (header.empty())
			{
				header = cols;
				for (const char* name : {"id", "file", "type", "format", "author", "tool", "licence", "source"})
					if (std::find(header.begin(), header.end(), name) == header.end())
						return at + "no column " + name;
				continue;
			}
			if (cols.size() != header.size())
				return at + "the number of columns differs from the header";
			std::map<std::string, std::string> row;
			for (size_t i = 0; i < cols.size(); ++i)
				row[header[i]] = cols[i];
			for (const char* name : {"id", "file", "type", "author", "licence"})
				if (blank(row[name]))
					return at + "empty " + name;
			if (row["licence"] == "LicenseRef-RV2-Art" && blank(row["tool"]))
				return at + "empty tool";
			const std::string& type = row["type"];
			if (type != "texture" && type != "sound" && type != "model" && type != "font" && type != "video")
				return at + "unknown type " + type;
			if (outside(row["id"]) || outside(row["file"]))
				return at + "id and file must stay inside the pack";
			std::string key = row["id"];
			std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c)
						   { return (char)std::tolower(c); });
			if (!ids.insert(key).second)
				return at + "duplicate id " + row["id"];
			std::error_code ec;
			if (row["source"] != "missing" && !fs::is_regular_file(pack / "main" / row["file"], ec))
				return at + row["file"] + " is not in the pack";
		}
		return header.empty() ? "pack.tsv has no header row" : "";
	}

	// Canonical form with a trailing '/'
	std::string rootString(const fs::path & dir)
	{
		std::error_code ec;
		std::string s = fs::weakly_canonical(dir, ec).generic_string();
		if (!s.empty() && s.back() != '/')
			s += '/';
		return s;
	}

	std::string g_artPackDir;

	// Copies the file under its old name (bv2.cfg, bv2.db) to the new one when only the old exists: pref dirs that the
	// migration does not touch, such as BV2_PREF_DIR on servers (ROBO-281)
	void adoptOldName(const fs::path& dir, const char* oldName, const char* newName)
	{
		std::error_code ec;
		if (!fs::exists(dir / newName, ec) && fs::is_regular_file(dir / oldName, ec))
			fs::copy_file(dir / oldName, dir / newName, ec);
	}

	// The user folder (ROBO-281): "RoboViolence" in the OS's app data folder, the art pack in its assets/ (Windows:
	// %LOCALAPPDATA%\RoboViolence\assets), or both inside BV2_PREF_DIR when that overrides it. Also sets
	// g_artPackDir and runs the one-time copy of the old BaboViolent2/bv2 folder.
	std::string computePrefDir(const std::string& artVersion)
	{
		std::string over = getEnv("BV2_PREF_DIR");
		fs::path base;
		std::string note;
		if (!over.empty())
		{
			base = over;
			g_artPackDir = (base / "assets").generic_string();
		}
		else
		{
#ifdef BV2_PLATFORM_WINDOWS
			std::string appdata = getEnv("APPDATA"), local = getEnv("LOCALAPPDATA");
			fs::path root = appdata.empty() ? fs::path(".") : fs::path(appdata);
			fs::path artRoot = local.empty() ? root : fs::path(local); // roaming profiles copy %APPDATA%
#elif defined(BV2_PLATFORM_MACOS)
			fs::path root = fs::path(getEnv("HOME")) / "Library" / "Application Support";
			fs::path artRoot = root;
#else
			std::string xdg = getEnv("XDG_DATA_HOME");
			fs::path root = xdg.empty() ? fs::path(getEnv("HOME")) / ".local" / "share" : fs::path(xdg);
			fs::path artRoot = root;
#endif
			const fs::path old = root / "BaboViolent2";
			base = root / "RoboViolence";
			g_artPackDir = (artRoot / "RoboViolence" / "assets").generic_string();
			note = bv2::migrateUserFolder((old / "bv2").generic_string(), (old / "robo_art").generic_string(),
										  base.generic_string(), g_artPackDir, artVersion);
		}
		std::error_code ec;
		fs::create_directories(base, ec);
		if (!note.empty()) // stdout, and a file players can attach to a bug report (console.log starts empty each run)
		{
			std::printf("%s\n", note.c_str());
			std::ofstream(base / "migration.log", std::ios::app) << note << "\n";
		}
		adoptOldName(base, "bv2.cfg", "roboviolence.cfg");
		adoptOldName(base, "bv2.db", "roboviolence.db");
		std::string s = base.generic_string();
		if (s.empty() || s.back() != '/')
			s += '/';
		return s;
	}

	void applyFile(const std::string & file, bool transient)
	{
		std::error_code ec;
		if (!fs::is_regular_file(file, ec))
			return;
		std::string f = file;
		if (transient)
			dksvarLoadConfigTransient((char *)f.c_str());
		else
			dksvarLoadConfig((char *)f.c_str());
	}

	// Settings that ship with the release, not player settings: roboviolence.cfg neither saves nor sets them (ADR 0028).
	// Builds up to 0.0.1 saved cl_masterServers "" there, which would otherwise hide the built-in master.
	const char * const kReleaseSettings[] = { "cl_masterServers" };

	void applySavedSettings(const std::string & cfg)
	{
		std::vector<CString> release;
		for (const char * name : kReleaseSettings)
			release.push_back(dksvarGetValue(name));
		std::error_code ec;
		if (!fs::exists(cfg, ec))
			dksvarSaveConfig((char *)cfg.c_str());
		applyFile(cfg, false);
		for (size_t i = 0; i < release.size(); ++i)
			dksvarSetTransient(kReleaseSettings[i], release[i].s); // undo roboviolence.cfg; transient, so never saved again
	}

	void applyEnv(const char * envName, const char * varName)
	{
		std::string v = getEnv(envName);
		if (!v.empty())
			dksvarSetTransient(varName, v.c_str());
	}
}

namespace bv2
{
	bool pathsInit(const char* argv0, const std::string& artVersion, const std::string& pack)
	{
		g_prefDir = computePrefDir(artVersion);

		std::vector<fs::path> candidates;
		std::string exe = exeDir(argv0);
		if (!exe.empty())
		{
			fs::path e(exe);
#ifdef BV2_PLATFORM_MACOS
			candidates.push_back(e.parent_path() / "Resources"); // roboviolence.app/Contents/MacOS -> Contents/Resources
#endif
			candidates.push_back(e.parent_path() / "share" / "roboviolence"); // <prefix>/bin -> <prefix>/share/roboviolence
			candidates.push_back(e);
		}
		candidates.push_back(fs::current_path());
		g_packageRoot.clear();
		for (size_t i = 0; i < candidates.size() && g_packageRoot.empty(); ++i)
			if (hasMain(candidates[i]))
				g_packageRoot = rootString(candidates[i]);

		std::error_code ec;
		if (fs::exists(fs::path(g_prefDir) / "data-dir.txt", ec)) // ADR 0042's BV2 data folder or placeholders choice
			std::printf("data-dir.txt in %s is ignored: BV2 data is unsupported (ADR ROBO-278), the game starts on the default art\n",
						g_prefDir.c_str());
		const std::string chosen = pack.empty() ? getEnv("BV2_DATA_DIR") : pack;
		g_packRefusal.clear();
		if (!chosen.empty())
		{
			fs::path themeRoot = findPack((fs::path(g_prefDir) / "packs" / chosen).string());
			if (themeRoot.empty())
				themeRoot = findPack(chosen);
			// A server (no artVersion) may take a pack only for its maps: a bad row must not lose them
			const std::string problem = themeRoot.empty() ? "no such pack, or its main/pack.tsv is missing" : artVersion.empty() ? ""
																																 : packProblem(themeRoot);
			if (problem.empty())
				return setDataRoot(themeRoot.generic_string());
			g_packRefusal = "theme pack " + chosen + " is refused, playing on the default art: " + problem;
			std::printf("%s\n", g_packRefusal.c_str());
		}
		if (!g_packageRoot.empty())
			return setDataRoot(g_packageRoot);
		g_dataRoot.clear();
		return false;
	}

	bool setDataRoot(const std::string & dir)
	{
		std::error_code ec;
		g_dataRoot = rootString(dir);
		fs::current_path(dir, ec);
		return !ec;
	}

	std::string contentFile(const std::string & rel)
	{
		std::error_code ec;
		if (!g_packageRoot.empty() && fs::exists(g_packageRoot + rel, ec))
			return g_packageRoot + rel;
		return rel;
	}

	const std::string& artPackDir()
	{
		return g_artPackDir;
	}

	std::string migrateUserFolder(const std::string& oldPref, const std::string& oldArt, const std::string& newBase,
								  const std::string& newArt, const std::string& artVersion)
	{
		std::error_code ec;
		const fs::path base(newBase), partial(newBase + ".partial");
		if (fs::exists(base, ec) || !fs::is_directory(oldPref, ec))
			return "";
		fs::remove_all(partial, ec);
		fs::copy(oldPref, partial, fs::copy_options::recursive, ec);
		const char* const renames[2][2] = {{"bv2.cfg", "roboviolence.cfg"}, {"bv2.db", "roboviolence.db"}};
		for (int i = 0; i < 2 && !ec; ++i)
			if (fs::exists(partial / renames[i][0], ec))
				fs::rename(partial / renames[i][0], partial / renames[i][1], ec);
		if (!ec)
		{
			char date[16] = "";
			const std::time_t now = std::time(nullptr);
			if (const std::tm* t = std::localtime(&now))
				std::strftime(date, sizeof(date), "%Y-%m-%d", t);
			std::ofstream out(partial / "migrated-from.txt");
			out << oldPref << "\n"
				<< date << "\n";
			if (!out.flush())
				ec = std::make_error_code(std::errc::io_error);
		}
		if (!ec)
			fs::rename(partial, base, ec);
		if (ec)
		{
			std::error_code ignored;
			fs::remove_all(partial, ignored);
			return "user folder: could not copy " + oldPref + " to " + newBase + " (" + ec.message() + "), starting on defaults";
		}
		std::string note = "user folder: copied " + oldPref + " to " + newBase;
		std::ifstream versionFile(fs::path(oldArt) / "VERSION");
		std::string version;
		std::getline(versionFile, version);
		versionFile.close(); // closed before the copy: Windows
		// Same test as artPackInstalled (ArtPack.cpp), which the server build doesn't link
		const fs::path art(newArt), artPartial(newArt + ".partial");
		if (version.empty() || version != artVersion || !fs::is_regular_file(fs::path(oldArt) / "main" / "pack.tsv", ec) ||
			fs::exists(art, ec))
			return note;
		fs::remove_all(artPartial, ec);
		fs::create_directories(art.parent_path(), ec);
		fs::copy(oldArt, artPartial, fs::copy_options::recursive, ec);
		if (!ec)
			fs::rename(artPartial, art, ec);
		if (ec)
		{
			std::error_code ignored;
			fs::remove_all(artPartial, ignored);
			return note + "; the art pack could not be copied and downloads again";
		}
		return note + " and the art pack to " + newArt;
	}

	std::string buildPacksDir(const std::string& packageRoot)
	{
		if (packageRoot.empty())
			return "";
		std::error_code ec;
		const fs::path main = fs::canonical(fs::path(packageRoot) / "main", ec);
		if (ec)
			return "";
		const fs::path packs = main.parent_path() / "packs";
		if (!fs::is_directory(packs, ec))
			return "";
		return rootString(packs);
	}

	const std::string& packRefusal()
	{
		return g_packRefusal;
	}
	const std::string & dataRoot() { return g_dataRoot; }
	const std::string & packageRoot() { return g_packageRoot; }
	const std::string & prefDir() { return g_prefDir; }

	std::string expandHome(const std::string& path)
	{
#ifdef BV2_PLATFORM_WINDOWS
		const std::string home = getEnv("USERPROFILE");
#else
		const std::string home = getEnv("HOME");
#endif
		return path.compare(0, 2, "~/") == 0 && !home.empty() ? home + path.substr(1) : path;
	}

	std::string userFile(const std::string & name)
	{
		fs::path p = fs::path(g_prefDir) / name;
		std::error_code ec;
		fs::create_directories(p.parent_path(), ec);
		return p.generic_string();
	}

	std::string saveScreenshot(const std::string& osFolder, const std::string& name,
							   const std::function<bool(const std::string&)>& write)
	{
		if (!osFolder.empty() && getEnv("BV2_PREF_DIR").empty())
		{
			const fs::path path = fs::path(osFolder) / "RoboViolence" / name;
			std::error_code ec;
			fs::create_directories(path.parent_path(), ec);
			if (write(path.generic_string()))
				return path.generic_string();
		}
		const std::string path = userFile("screenshots/" + name);
		return write(path) ? path : std::string();
	}

	bool isMapName(const std::string & name)
	{
		if (name.empty() || name.size() > 15 || name.front() == ' ' || name.back() == ' ')
			return false;
		if (name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_- ") != std::string::npos)
			return false;
		std::string upper = name;
		std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return (char)std::toupper(c); });
		if (upper == "CON" || upper == "PRN" || upper == "AUX" || upper == "NUL")
			return false;
		if (upper.size() == 4 && (upper.compare(0, 3, "COM") == 0 || upper.compare(0, 3, "LPT") == 0) && upper[3] >= '1' && upper[3] <= '9')
			return false;
		return true;
	}

	std::vector<std::string> listMapNames()
	{
		std::vector<std::string> names;
		const std::string dirs[3] = {"main/maps", g_prefDir + "maps", g_packageRoot.empty() ? std::string() : g_packageRoot + "main/maps"};
		for (int d = 0; d < 3; ++d)
		{
			std::error_code ec;
			for (fs::directory_iterator it(dirs[d], ec), end; !ec && it != end; it.increment(ec))
			{
				const fs::path & p = it->path();
				std::string ext = p.extension().string();
				std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
				if (ext == ".bvm" && isMapName(p.stem().string()))
					names.push_back(p.stem().string());
			}
		}
		std::sort(names.begin(), names.end());
		names.erase(std::unique(names.begin(), names.end()), names.end());
		return names;
	}

	std::string mapFileForRead(const std::string & name)
	{
		std::string user = g_prefDir + "maps/" + name + ".bvm";
		std::error_code ec;
		if (fs::is_regular_file(user, ec))
			return user;
		std::string data = "main/maps/" + name + ".bvm";
		if (fs::is_regular_file(data, ec) || g_packageRoot.empty())
			return data;
		std::string package = g_packageRoot + data; // the game's own maps, also with BV2_DATA_DIR
		return fs::is_regular_file(package, ec) ? package : data;
	}

	bool mapExists(const std::string& name)
	{
		FILE* file = fopen(mapFileForRead(name).c_str(), "rb");
		if (file)
			fclose(file);
		return file != 0;
	}

	std::string mapFileForWrite(const std::string & name)
	{
		return userFile("maps/" + name + ".bvm");
	}

	std::string configFile()
	{
		return g_prefDir + "roboviolence.cfg";
	}

	std::string loadConfigLayers(int argc, const char * const * argv)
	{
		// 1. defaults shipped with the game
		std::string defaults = contentFile("main/roboviolence.defaults.cfg");
		std::error_code ec;
		const std::string oldDefaults = contentFile("main/bv2.example.cfg"); // its name before ROBO-060
		if (!fs::exists(defaults, ec) && fs::exists(oldDefaults, ec))
		{
			std::printf("%s: rename this file to roboviolence.defaults.cfg, the old name is deprecated\n", oldDefaults.c_str());
			defaults = oldDefaults;
		}
		applyFile(defaults, false);

		// 2. the user's saved settings; the first run writes them out from the defaults
		std::string cfg = configFile();
		applySavedSettings(cfg);

		// 3. local overrides: config/local/*.cfg beside the package's main/ (ADR 0016), then --config files
		std::vector<std::string> dirs(1, g_packageRoot + "config/local");
		for (size_t d = 0; d < dirs.size(); ++d)
		{
			std::vector<std::string> files;
			for (fs::directory_iterator it(dirs[d], ec), end; !ec && it != end; it.increment(ec))
				if (it->path().extension() == ".cfg")
					files.push_back(it->path().generic_string());
			std::sort(files.begin(), files.end());
			for (size_t i = 0; i < files.size(); ++i)
				applyFile(files[i], true);
		}
		for (int i = 1; i + 1 < argc; ++i)
			if (std::strcmp(argv[i], "--config") == 0)
				applyFile(argv[i + 1], true);

		// 4. environment
		applyEnv("BV2_MASTER_SERVERS", "cl_masterServers");
		applyEnv("BV2_ACCOUNT_URL", "cl_accountURL");
		applyEnv("BV2_SV_PASSWORD", "sv_password");
		applyEnv("BV2_SV_BOTS", "sv_bots");
		applyEnv("BV2_ADMIN_USER", "zsv_adminUser");
		applyEnv("BV2_ADMIN_PASS", "zsv_adminPass");
		applyEnv("BV2_PUBLIC_ADDRESS", "sv_publicAddress");
		applyEnv("BV2_WEBSOCKET_PORT", "sv_webSocketPort");
		applyEnv("BV2_WEBSOCKET_PROXY", "sv_webSocketProxy");
		applyEnv("BV2_ADMIN_API_PORT", "zsv_adminApiPort");
		applyEnv("BV2_ADMIN_API_BIND", "zsv_adminApiBind");
		applyEnv("BV2_ADMIN_API_PROXY", "zsv_adminApiProxy");
		return cfg;
	}

	sqlite3 * openClientDb()
	{
		sqlite3 * db = 0;
		std::string path = userFile("roboviolence.db");
		if (sqlite3_open(path.c_str(), &db) != SQLITE_OK)
		{
			if (db)
				sqlite3_close(db);
			return 0;
		}
		// The master list and account URL live in the config now.
		// Constant DDL and defaults, no data: sqlite3_exec is fine here (Phase B step 6).
		sqlite3_exec(db,
			"CREATE TABLE IF NOT EXISTS LauncherSettings (Name TEXT, Value TEXT);"
			"CREATE TABLE IF NOT EXISTS MasterServers (Score NUMERIC, ID INTEGER PRIMARY KEY, IP TEXT, Location TEXT, Port NUMERIC);"
			"INSERT INTO LauncherSettings (Name, Value) SELECT 'Version', '2.11' WHERE NOT EXISTS (SELECT 1 FROM LauncherSettings WHERE Name = 'Version');"
			"INSERT INTO LauncherSettings (Name, Value) SELECT 'DBVersion', '8' WHERE NOT EXISTS (SELECT 1 FROM LauncherSettings WHERE Name = 'DBVersion');"
			"INSERT INTO LauncherSettings (Name, Value) SELECT 'AccountURL', '' WHERE NOT EXISTS (SELECT 1 FROM LauncherSettings WHERE Name = 'AccountURL');",
			0, 0, 0);
		return db;
	}

	std::vector<HostPort> parseHostPorts(const std::string & list)
	{
		std::vector<HostPort> out;
		std::string token;
		std::istringstream in(list);
		while (std::getline(in, token, ','))
		{
			std::istringstream words(token);
			std::string w;
			while (words >> w)
			{
				HostPort hp;
				hp.port = 11112;
				size_t colon = w.rfind(':');
				if (colon != std::string::npos && colon + 1 < w.size())
				{
					hp.host = w.substr(0, colon);
					hp.port = std::atoi(w.c_str() + colon + 1);
				}
				else
					hp.host = w;
				if (hp.host == "none")
					continue; // "none": no master (BV2_MASTER_SERVERS=none)
				if (!hp.host.empty() && hp.port > 0 && hp.port < 65536)
					out.push_back(hp);
			}
		}
		return out;
	}

	HostPort parseServerAddress(std::string address, int defaultPort)
	{
		std::replace(address.begin(), address.end(), ':', ' ');
		std::istringstream words(address);
		HostPort server{"", defaultPort};
		std::string port;
		words >> server.host;
		if (words >> port)
			server.port = (int)std::strtol(port.c_str(), nullptr, 10);
		return server;
	}
}
