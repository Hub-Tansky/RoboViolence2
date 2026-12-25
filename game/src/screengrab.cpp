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

#ifndef CONSOLE
#include "screengrab.h"
#	include "UiKit.h"
#	include "Paths.h"
#	include <algorithm>
#	include <chrono>
#	include <future>
#	include <string>
#	include <vector>
#	include "Zeven.h"
#	include "GameVar.h"
#	include "Console.h"
#	include "Game.h"
#	include "Player.h"
#	include "Scene.h"
#	include "glheaders.h"
#	include <time.h>
#	include <stdio.h>

extern Scene* scene;

// Reads the back buffer (call after rendering, before the swap) as top-down RGB rows
static std::vector<unsigned char> readFrame(int width, int height)
{
	const size_t stride = (size_t)width * 3;
	std::vector<unsigned char> pixels(stride * height);
	glReadBuffer(GL_BACK);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
	glPixelStorei(GL_PACK_ALIGNMENT, 4);
	for (int y = 0; y < height / 2; ++y) // OpenGL rows start at the bottom
		std::swap_ranges(pixels.begin() + y * stride, pixels.begin() + (y + 1) * stride, pixels.end() - (y + 1) * stride);
	return pixels;
}

// The next frame's file for SaveRequestedScreenGrab: the screenshot console command's path, or, with requestedByKey
// (P and L keys), a name without extension for bv2::saveScreenshot
static std::string requestedGrab;
static bool requestedByKey = false;
static bool requestedTexts = false;

// The P or L key grab a worker is writing: compressing a 1080p frame takes about half a second
static std::future<std::string> savingGrab; // the path saved, "" when it failed
static std::string savingName;

void RequestScreenGrab(const std::string& filename, bool texts)
{
	requestedGrab = filename;
	requestedByKey = false;
	requestedTexts = texts;
	if (texts)
		ui::kit::startTextTrace();
	else
		ui::kit::takeTextTrace(); // a P/L grab after a screenshot command in the same frame ends that trace
}

static bool saveStats(const std::string& file)
{
	const char* path = file.c_str();
	FILE* pFile;
	pFile = fopen(path, "w");
	if (pFile != NULL)
	{
		/*
	CString mapName;

	// Le type de jeu et les scores
	int gameType;
   int spawnType;
   int subGameType;
	int blueScore;
	int redScore;
	int blueWin;
	int redWin;
   */
		Game* pGame = scene->client->game;

		fputs(pGame->mapName.s, pFile);
		fprintf(pFile, "\nBlue:%d\nRed:%d\n", pGame->blueScore, pGame->redScore);

		for (int i = 0; i < MAX_PLAYER; ++i)
		{
			if (pGame->players[i])
			{
				Player* pPlayer = pGame->players[i];
				fprintf(pFile, "PlayerName:%s\n", textColorLess(pPlayer->name).s);
				fprintf(pFile, "PlayerId:%d\nTeamId:%d\n", pPlayer->playerID, pPlayer->teamID);
				fprintf(pFile, "Kills:%d\n", pPlayer->kills);
				fprintf(pFile, "Deaths:%d\n", pPlayer->deaths);
				fprintf(pFile, "Damage:%f\n", pPlayer->dmg);
				fprintf(pFile, "FlagAttempts:%d\n", pPlayer->flagAttempts);
				fprintf(pFile, "Returns:%d\n", pPlayer->returns);
				fprintf(pFile, "Score:%d\n", pPlayer->score);
			}
		}

		const bool written = !ferror(pFile);
		return fclose(pFile) == 0 && written;
	}

	return false;
}

static void reportSaved(const std::string& path, const std::string& wanted)
{
	console->add(CString((path.empty() ? "\x4> could not save " + wanted : "\x9> saved " + path).c_str()));
}

void FinishScreenGrab()
{
	if (savingGrab.valid())
		reportSaved(savingGrab.get(), savingName);
}

void SaveRequestedScreenGrab()
{
	if (savingGrab.valid() && savingGrab.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
		FinishScreenGrab();
	if (requestedGrab.empty() || (requestedByKey && savingGrab.valid())) // a second key grab waits for the first
		return;
	CVector2i res = dkwGetResolution();
	const int width = res.x(), height = res.y();
	const auto savePng = [width, height, frame = readFrame(width, height)](const std::string& path)
	{ return dkwSavePng(path.c_str(), width, height, frame.data()); };
	if (requestedByKey)
	{
		savingName = requestedGrab + ".png";
		savingGrab = std::async(std::launch::async, bv2::saveScreenshot, dkwScreenshotsFolder(), savingName, savePng);
	}
	else // at once: a script reads the file next
		reportSaved(savePng(requestedGrab) ? requestedGrab : "", requestedGrab);
	if (requestedTexts)
	{
		const std::string lines = ui::kit::takeTextTrace();
		const std::string path = requestedGrab.substr(0, requestedGrab.size() - 4) + ".texts.tsv";
		if (FILE* f = fopen(path.c_str(), "w"))
		{
			fwrite(lines.data(), 1, lines.size(), f);
			fclose(f);
			reportSaved(path, path);
		}
	}
	requestedGrab.clear();
}

// A key grab still waits for the one before it: more presses are ignored until its frame is taken
static bool keyGrabPending()
{
	return requestedByKey && !requestedGrab.empty();
}

// Requests the next frame under the local time; returns that name, without extension
static std::string requestKeyGrab()
{
	char name[64] = "RoboViolence";
	const time_t now = ::time(nullptr);
	if (const tm* t = localtime(&now))
		strftime(name, sizeof(name), "RoboViolence_%Y-%m-%d_%H-%M-%S", t);
	RequestScreenGrab(name);
	requestedByKey = true;
	return name;
}

void SaveScreenGrabAuto()
{
	if (!keyGrabPending())
		requestKeyGrab();
}

void SaveStatsAuto()
{
	if (keyGrabPending())
		return;
	const std::string file = requestKeyGrab() + ".txt";
	reportSaved(bv2::saveScreenshot(dkwScreenshotsFolder(), file, saveStats), file);
}

#endif
