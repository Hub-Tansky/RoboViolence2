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

#ifndef BV2_PATHS_H
#define BV2_PATHS_H

#include <string>
#include <vector>

struct sqlite3;

// Where the game finds its content and keeps user data, and how config layers are applied (ADR 0007).
//
//   content (read-only)  <dataRoot>/main/...   found by bv2PathsInit(); the process then chdir()s to dataRoot,
//                                              so the code's "main/..." paths keep working
//   package content      <packageRoot>/main/...  launch scripts, languages, bv2.example.cfg; see contentFile() (ADR 0016);
//                                              the game's own maps, see mapFileForRead() (ADR 0054)
//   user data (writable) <prefDir>/...         roboviolence.cfg, roboviolence.db, banlist, console.log, screenshots,
//                                              saved maps (ROBO-281: was BaboViolent2/bv2/)
namespace bv2
{
	// Finds packageRoot (the app bundle, <exe>/../share/bv2, next to the exe, the working directory, in that order;
	// the first with a main/ folder wins) and dataRoot (the folder findDataIn finds in BV2_DATA_DIR, else packageRoot),
	// creates prefDir and changes into dataRoot. The first start after the move copies the old user folder (see
	// migrateUserFolder); artVersion is the art pack this build pins ("" for servers: no art pack is copied).
	// Returns false when no main/ folder exists anywhere (the game can still run servers without content).
	bool pathsInit(const char* argv0, const std::string& artVersion = "");

	const std::string & dataRoot();
	const std::string & packageRoot();
	// True when BV2_DATA_DIR supplied the data root
	bool dataFromEnv();

	// Makes dir (a folder holding main/) the data root and changes into it
	bool setDataRoot(const std::string & dir);

	// Path of content the package owns ("main/LaunchScript/CTF.cfg"): packageRoot() + rel when it exists there,
	// else rel (relative to the data root)
	std::string contentFile(const std::string & rel);

	// The folder holding BV2 data (main/textures/) at dir, at its parent when dir is main/, at dir/Content, at
	// dir/BaboViolent2/Content (the upstream repository) or one level deeper in a folder of dir's own name
	// (Windows Extract All); "" when none. Surrounding spaces and one pair of quotes ("Copy as path") are ignored.
	std::string findDataIn(const std::string & dir);

	// The player's data folder saved in prefDir()/data-dir.txt; "" when unset or it no longer holds data
	std::string savedDataDir();
	void saveDataDir(const std::string & dir);
	// The player's choice to play without BV2 data, saved in data-dir.txt instead of a folder (ADR 0042)
	void savePlaceholdersChoice();
	bool placeholdersSaved();

	// The data root when it is the player's BV2 data, "" when the game runs on the package's placeholders
	std::string playerDataDir();

	// Options > Game assets (ADR 0042): empty text saves the placeholders choice, a folder with BV2 data is saved,
	// anything else is not
	enum class DataDirField { Placeholders, Saved, NoData };
	DataDirField saveDataDirField(const std::string & text);

	// What the client starts on, BV2_DATA_DIR and --placeholders aside (ADR 0042): the saved folder; nothing when
	// placeholders were chosen; else a detected folder; else nothing, and ask is true (the first-run box)
	struct StartData
	{
		std::string dir;
		bool ask;
	};
	StartData startDataDir();

	// Where the first-run download installs the original data, without a trailing '/': BaboViolent2/original in the OS's
	// app data folder (the old user folder's parent, ROBO-281), or inside BV2_PREF_DIR when that overrides it
	const std::string & originalDataDir();

	// Where the Robo Violence 2 art pack is downloaded (ROBO-260): assets/ in the user folder, %LOCALAPPDATA%\RoboViolence\assets
	// on Windows, <BV2_PREF_DIR>/assets with the override (ROBO-281)
	const std::string& artPackDir();

	// The one-time move to the RoboViolence user folder (ROBO-281). Runs when newBase doesn't exist and oldPref does:
	// copies oldPref (never moves it) into newBase.partial, renames bv2.cfg and bv2.db to roboviolence.*, writes
	// migrated-from.txt (old path and date) and renames the folder to newBase. oldArt is copied to newArt the same way
	// when its VERSION is artVersion; otherwise the art downloads fresh. A failure removes the .partial folder, so the
	// game starts on defaults. Returns the log line (pathsInit prints it and appends it to <newBase>/migration.log), ""
	// when nothing ran.
	std::string migrateUserFolder(const std::string& oldPref, const std::string& oldArt, const std::string& newBase,
								  const std::string& newArt, const std::string& artVersion);

	// Packs the build fetched (ROBO-261, ADR ROBO-261): "packs/" beside the real folder of packageRoot's main/ (symlinks
	// resolved, so the macOS development bundle finds the build tree's), with a trailing '/'; "" when there is none
	std::string buildPacksDir(const std::string& packageRoot);

	// BV2 data in usual places: originalDataDir(), the build's packs/original (ROBO-261), BaboViolent2-master or BaboViolent2 in ~/Downloads, ~/Desktop, ~/Documents;
	// on Windows also "BaboViolent 2" or BaboViolent2 in Program Files; "" when none
	std::string detectDataDir();

	// Writable per-user directory, always ends with '/': RoboViolence/ in %APPDATA%, ~/Library/Application Support or
	// $XDG_DATA_HOME (~/.local/share). BV2_PREF_DIR overrides it (read-only installs, tests, servers).
	const std::string & prefDir();

	// prefDir() + name, creating missing parent directories
	std::string userFile(const std::string & name);

	// A map name the editor may save, the Host tab lists and a client may request (Q-S6): 1 to 15 of A-Z a-z 0-9 _ - and
	// inner spaces, and not a Windows device name (CON, PRN, AUX, NUL, COM1-9, LPT1-9, any case)
	bool isMapName(const std::string & name);

	// .bvm files in main/maps, prefDir()/maps and packageRoot()/main/maps (the game's own maps, content/maps) whose stem
	// isMapName, names without extension, sorted
	std::vector<std::string> listMapNames();

	// Path of a map to read: prefDir()/maps/<name>.bvm when it exists, else main/maps/<name>.bvm in the data root, else
	// packageRoot()/main/maps/<name>.bvm when it exists there, else main/maps/<name>.bvm
	std::string mapFileForRead(const std::string & name);

	// Path to write a map to: prefDir()/maps/<name>.bvm
	std::string mapFileForWrite(const std::string & name);

	// Loads the config layers, later ones overriding earlier ones:
	//   1. main/bv2.example.cfg        defaults shipped with the game
	//   2. prefDir()/roboviolence.cfg  the user's saved settings (created from the defaults on first run; copied from an
	//                                  old bv2.cfg in the same folder, ROBO-281)
	//   3. config/local/*.cfg and --config <file> (argv)   server and local overrides, never saved back
	//   4. environment: BV2_MASTER_SERVERS, BV2_ACCOUNT_URL, BV2_SV_PASSWORD, BV2_SV_BOTS, BV2_ADMIN_USER, BV2_ADMIN_PASS   never saved back
	// cl_masterServers is never saved and layer 2 cannot set it (ADR 0028).
	// Call after dksvarInit(). Returns the path of the saved roboviolence.cfg.
	std::string loadConfigLayers(int argc, const char * const * argv);

	// The user's saved config file (prefDir()/roboviolence.cfg)
	std::string configFile();

	// Opens prefDir()/roboviolence.db, creating the tables on first use (content-seed/bv2.sql). Close with sqlite3_close.
	sqlite3 * openClientDb();

	// "host:port" entries from cl_masterServers (comma or space separated); port defaults to 11112; a "none" entry is skipped, so "none" alone means no master
	struct HostPort { std::string host; int port; };
	std::vector<HostPort> parseHostPorts(const std::string & list);
}

#endif
