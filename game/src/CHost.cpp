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

#include "UiKit.h"
#include "Lang.h"
#include "AssetRegistry.h"

#ifndef CONSOLE

#include "Paths.h"
#include "CHost.h"
#ifdef BV2_PLATFORM_WINDOWS
#include <direct.h>
#endif
#include "Map.h"
#include "FileIO.h"
#include "Scene.h"
#include "Console.h"
#	include "CMenuManager.h"
#	include <algorithm>

extern Scene * scene;


CVector2i g_size;
CVector2f g_sizeReal;
char g_mapAuthor[25];

unsigned int loadMapPreview(CString mapFilename)
{
	if (mapFilename.len() > 15) mapFilename.resize(15);
	g_mapAuthor[0] = 0;

	// Ses cells
	map_cell * cells = 0;

	// On essaye d'abords de lire la map
	FileIO file(CString("%s", bv2::mapFileForRead(mapFilename.s).c_str()), "rb");
	if (!file.isValid())
	{
		return 0;
	}
	else
	{
		// On le load ici
		unsigned long mapVersion = file.getULong();

		bv2::decor::takeDecorSection(mapVersion); // ROBO-298: the section is not needed here
		switch (mapVersion)
		{
		case 10010:
			g_size[0] = file.getInt();
			g_size[1] = file.getInt();
			cells = new map_cell[g_size[0]*g_size[1]];
			for (int j=0;j<g_size[1];++j)
			{
				for (int i=0;i<g_size[0];++i)
				{
					unsigned char data = file.getUByte();
					cells[j*g_size[0]+i].passable = (data & 128)?true:false;
					cells[j*g_size[0]+i].height = (data & 127);
					data = file.getUByte();
				}
			}
			break;
		case 10011:
			g_size[0] = file.getInt();
			g_size[1] = file.getInt();
			cells = new map_cell[g_size[0]*g_size[1]];
			for (int j=0;j<g_size[1];++j)
			{
				for (int i=0;i<g_size[0];++i)
				{
					unsigned char data = file.getUByte();
					cells[j*g_size[0]+i].passable = (data & 128)?true:false;
					cells[j*g_size[0]+i].height = (data & 127);
					data = file.getUByte();
				}
			}
			break;
		case 20201:
			{
				int theme = file.getInt();
				int weather = file.getInt();
				g_size[0] = file.getInt();
				g_size[1] = file.getInt();
				cells = new map_cell[g_size[0]*g_size[1]];
				for (int j=0;j<g_size[1];++j)
				{
					for (int i=0;i<g_size[0];++i)
					{
						unsigned char data = file.getUByte();
						cells[j*g_size[0]+i].passable = (data & 128)?true:false;
						cells[j*g_size[0]+i].height = (data & 127);
						data = file.getUByte();
					}
				}
				break;
			}
		case 20202:
			{
				char * author_name_buffer = file.getByteArray(25);
				author_name_buffer[24] = '\0';
				snprintf(g_mapAuthor, sizeof(g_mapAuthor), "%s", author_name_buffer);
				delete[] author_name_buffer;
				int theme = file.getInt();
				int weather = file.getInt();
				g_size[0] = file.getInt();
				g_size[1] = file.getInt();
				cells = new map_cell[g_size[0]*g_size[1]];
				for (int j=0;j<g_size[1];++j)
				{
					for (int i=0;i<g_size[0];++i)
					{
						unsigned char data = file.getUByte();
						cells[j*g_size[0]+i].passable = (data & 128)?true:false;
						cells[j*g_size[0]+i].height = (data & 127);
						data = file.getUByte();
					}
				}
				break;
			}
		}
	}

	if (!cells) // unknown version: nothing read, nothing to preview (ROBO-195)
		return 0;

	// On cré l'espace pour la texture
	//--- Est-ce qu'on a une minimap possible de ça?
	FileIO* fileTGA = new FileIO(CString("main/modelmaps___/") + mapFilename + "/minimap.tga", "rb");
	unsigned int texMap = 0;
	if (fileTGA->isValid())
	{
		delete fileTGA;
		texMap = dktCreateTextureFromFile((CString("main/modelmaps___/") + mapFilename + "/minimap.tga").s, DKT_FILTER_NEAREST);
	}
	else
	{
		delete fileTGA;
		g_sizeReal[0] = 1.0f;
		g_sizeReal[1] = 1.0f;
		int width = 1;
		while(width < g_size[0])
		{
			width *= 2;
		}
		if(width != g_size[0])
		{
			g_sizeReal[0] = float(g_size[0]) / float(width);
		}
		int height = 1;
		while(height < g_size[1])
		{
			height *= 2;
		}
		if(height != g_size[1])
		{
			g_sizeReal[1] = float(g_size[1]) / float(height);
		}
		texMap = dktCreateEmptyTexture(width, height, 3, DKT_FILTER_NEAREST);

		const size_t textureDataSize = (size_t)width*height*3; // R18
		unsigned char * textureData = new unsigned char [textureDataSize];
		memset(textureData, 100, textureDataSize);

		// On rempli le data dans la texture
		for (int j=0;j<height;++j)
		{
			for (int i=0;i<width;++i)
			{
				if((i < g_size[0]) && (j < g_size[1]))
				{
					if (!cells[j*g_size[0]+i].passable)
					{
						textureData[(j*width+i)*3+0] = 200;
						textureData[(j*width+i)*3+1] = 200;
						textureData[(j*width+i)*3+2] = 200;
					}
				}
			}
		}

		dktCreateTextureFromBuffer(&texMap, textureData, width, height, 3, DKT_FILTER_NEAREST);

		// On efface notre data tempon
		delete [] textureData;
	}


	ZEVEN_SAFE_DELETE_ARRAY(cells);
	return texMap;
}

namespace
{
	const char* const MODES[4] = {"lang_welcome_freeForAll", "lang_welcome_teamDeathmatch", "lang_welcome_captureTheFlag", "lang_browser_champion"};
	const char* const SCORE_LABELS[4] = {"lang_host_playerScoreLimit", "lang_host_teamScoreLimit", "lang_host_captureLimit", "lang_host_playerScoreLimit"};
	const char* const RULESETS[2] = {"lang_host_normal", "lang_host_pro"};

	// A round 7 block: a plate with a heading and a rule (as in COption.cpp)
	void block(float x, float y, float w, float h, const char* label)
	{
		namespace k = ui::kit;
		k::plate(x, y, w, h, k::PANEL, &k::STEEL, .93f);
		k::text(label, x + 24 * k::R, y + 17 * k::R, 37 * k::R, k::HEADING);
		k::line(x + 24 * k::R, y + 62 * k::R, x + w - 24 * k::R);
	}

	CControl* spin(CControl* parent, CVector2i at, int width, int value, int low, int high, CListener* listener)
	{
		CControl* control = new CControl(parent, at, CVector2i(width, ui::kit::u(46)), CString("%i", value), listener, "SPIN");
		control->value = value;
		control->valueMin = low;
		control->valueMax = high;
		control->fontSize = 24 * ui::kit::R;
		return control;
	}

	CControl* cycle(CControl* parent, CVector2i at, int width, CListener* listener)
	{
		CControl* control = new CControl(parent, at, CVector2i(width, ui::kit::u(46)), "", listener, "BUTTON");
		control->noFill = true;
		return control;
	}
}

CHost::CHost(CControl* in_parent, CControl* in_alignTo)
{
	m_sfxClic = dksCreateSoundFromFile(bv2::assetPath("sounds/Button"), false);
	m_sfxOver = dksCreateSoundFromFile(bv2::assetPath("sounds/ControlOver"), false);

	parent = in_parent;

	// GUI round 7, S08 (ROBO-263): mock-up lengths are 1080p pixels from the page's top-left (UiKit.h)
	using ui::kit::u;
	const float R = ui::kit::R;
	const int w = ui::kit::pageWidth();
	instance = new CControl(parent, CVector2i(0, 0), CVector2i(w, ui::kit::PAGE_H), "", this, "FRAME", in_alignTo, CONTROL_SNAP_BOTTOM);
	instance->noFill = true;
	instance->scrolls = false;

	//--- Match, on the left
	const int lx = u(24), ly = u(245), lw = u(382);
	fld_mode = cycle(instance, CVector2i(lx, ly + u(30)), lw, this);
	spn_scoreLimit = spin(instance, CVector2i(lx, ly + u(127)), lw, gameVar.sv_scoreLimit, 0, 500, this);
	spn_winLimit = spin(instance, CVector2i(lx, ly + u(127)), lw, gameVar.sv_winLimit, 0, 500, this);
	spn_timeLimit = spin(instance, CVector2i(lx, ly + u(222)), lw, (int)(gameVar.sv_gameTimeLimit / 60.0f), 0, 120, this);

	btn_advanced = new CControl(instance, CVector2i(0, u(689)), CVector2i(u(283), u(53)), lang::tr("lang_host_advancedSettings"), this, "BUTTON");
	btn_advanced->icon = "down";
	advanced = false;

	//--- Map rotation in the middle: every installed map, the picked ones numbered in play order
	const int sessionW = u(406), ax = u(454), aw = w - ax - u(24) - sessionW;
	pnl_rotation = new CControl(instance, CVector2i(ax + u(24), ly), CVector2i(aw - u(48), u(401)), "", this, "FRAME");
	pnl_rotation->noFill = true;
	// three columns at full width, beside the scroll bar
	const int inner = aw - u(48) - u(40), columns = std::max(1, (inner + u(9)) / u(184)), tw = (inner - (columns - 1) * u(9)) / columns;
	mapNames.clear();
	for (const std::string& name : bv2::listMapNames())
		mapNames.push_back(CString("%s", name.c_str()));
	for (int i = 0; i < (int)mapNames.size(); ++i)
	{
		CControl* thumb = new CControl(pnl_rotation, CVector2i(i % columns * (tw + u(9)), i / columns * u(130)), CVector2i(tw, u(116)), "", this, "BUTTON");
		thumb->noFill = true;
		thumbs.push_back(thumb);
		mapTextures.push_back(loadMapPreview(mapNames[i]));
		mapSizes.push_back(g_size);
		mapCorners.push_back(g_sizeReal);
	}
	if (!mapNames.empty())
		rotation.push_back(0);

	//--- Session, on the right
	pnl_session = new CControl(instance, CVector2i(0, 0), instance->size, "", this, "FRAME");
	pnl_session->noFill = true;
	pnl_session->scrolls = false;
	const int sx = w - sessionW + u(24), sw = sessionW - u(48);
	txt_gameName = new CControl(pnl_session, CVector2i(sx, ly + u(30)), CVector2i(sw, u(46)), gameVar.sv_gameName, this, "EDIT");
	spn_maxPlayer = spin(pnl_session, CVector2i(sx, ly + u(129)), sw, gameVar.sv_maxPlayer, 1, 32, this);
	txt_password = new CControl(pnl_session, CVector2i(sx, ly + u(233)), CVector2i(sw, u(46)), gameVar.sv_password, this, "EDIT");
	txt_password->password = true;
	txt_password->placeholder = lang::tr("lang_browser_optional");
	txt_password->SetMaxCarac(15); // the 15 bytes a joining client sends (Client::join)

	//--- Advanced settings, in place of the map rotation and the session
	pnl_advanced = new CControl(instance, CVector2i(0, 0), instance->size, "", this, "FRAME");
	pnl_advanced->noFill = true;
	pnl_advanced->scrolls = false;
	pnl_advanced->visible = false;
	const int vx = ax + u(24), vw = (w - ax - u(48) - u(26)) / 2, c2 = vx + vw + u(26);
	fld_ruleset = cycle(pnl_advanced, CVector2i(vx, ly + u(30)), vw, this);
	spn_bots = spin(pnl_advanced, CVector2i(vx, ly + u(128)), vw, gameVar.sv_bots, 0, 32, this);
	spn_timeToSpawn = spin(pnl_advanced, CVector2i(c2, ly + u(128)), vw, (int)gameVar.sv_timeToSpawn, 0, 60, this);
	chk_forceRespawn = new CControl(pnl_advanced, CVector2i(vx, ly + u(218)), CVector2i(w - ax - u(48), u(27)), lang::tr("lang_host_respawnAutomaticallyWhenOffPress"), this, "CHECK");
	chk_forceRespawn->check = gameVar.sv_forceRespawn;
	spn_port = spin(pnl_advanced, CVector2i(c2, ly + u(30)), vw, gameVar.sv_port, 1000, 65000, this);
	chk_public = new CControl(pnl_advanced, CVector2i(vx, ly + u(186)), CVector2i(vw, u(27)), lang::tr("lang_host_listInGameBrowser"), this, "CHECK");
	chk_public->check = gameVar.sv_gamePublic;
	const auto secondary = [&](int x, int y, const char* name, bool on)
	{
		CControl* box = new CControl(pnl_advanced, CVector2i(x, ly + u(y)), CVector2i(vw, u(27)), lang::tr(name), this, "CHECK");
		box->check = on && gameVar.sv_enableSecondary;
		return box;
	};
	chk_knives = secondary(vx, 286, "lang_weapon_popupKnives", gameVar.sv_enableKnives);
	chk_shield = secondary(c2, 286, "lang_weapon_instantShield", gameVar.sv_enableShield);
	chk_nukeBot = secondary(vx, 318, "lang_weapon_nukeBot", gameVar.sv_enableNuclear);
	chk_miniBot = secondary(c2, 318, "lang_weapon_miniBot", gameVar.sv_enableMinibot);
	// Team rules across both columns, in team modes only; spawn protection keeps its default (sv_spawnImmunityTime 2 s)
	const int teamW = w - ax - u(48);
	chk_ff = new CControl(pnl_advanced, CVector2i(vx, ly + u(388)), CVector2i(teamW, u(27)), lang::tr("lang_host_hitsCanDamageTeammates"), this, "CHECK");
	chk_ff->check = gameVar.sv_friendlyFire;
	chk_ffReflect = new CControl(pnl_advanced, CVector2i(vx, ly + u(426)), CVector2i(teamW, u(27)), lang::tr("lang_host_youTakeDamageWhenYou"), this, "CHECK");
	chk_ffReflect->check = gameVar.sv_reflectedDamage;
	chk_autoBalance = new CControl(pnl_advanced, CVector2i(vx, ly + u(464)), CVector2i(teamW, u(27)), lang::tr("lang_host_assignPlayersToTeamsAnd"), this, "CHECK");
	chk_autoBalance->check = gameVar.sv_autoBalance;
	showModeFields();

	for (CControl* field : {txt_gameName, txt_password})
		field->fontSize = 24 * R;

	btn_start = new CControl(parent, CVector2i(0, 0), CVector2i(u(224), u(55)), lang::tr("lang_host_startAndJoin"), this, "BUTTON");
	btn_start->look = CControl::LOOK_PRIMARY;
	action = btn_start;
	statusLine = lang::tr("lang_host_theServerStopsWhenYou");

	animY = 0;
	velY = 0;
	originalY = instance->localPos[1];
}

CHost::~CHost()
{
	for (unsigned int& texture : mapTextures)
		dktDeleteTexture(&texture);
	dksDeleteSound(m_sfxClic);
	dksDeleteSound(m_sfxOver);
}


void CHost::MouseEnter(CControl * control)
{
	if (control->style == "BUTTON" || control->style == "CHECK")
		dksPlaySound(m_sfxOver, -1, 200);
}

void CHost::Click(CControl * control)
{
	if (control->style == "BUTTON" || control->style == "CHECK")
		dksPlaySound(m_sfxClic, -1, 200);

	// a cycle's left third steps back
	const int step = menuManager.mousePos[0] < control->pos[0] + control->size[0] / 3 ? -1 : 1;
	if (control == fld_mode)
	{
		gameVar.sv_gameType = (gameVar.sv_gameType + step + 3) % 3; // Champion is not offered (ROBO-263)
		showModeFields();
	}
	if (control == fld_ruleset)
		gameVar.sv_serverType = 1 - gameVar.sv_serverType;
	if (control == btn_advanced)
	{
		advanced = !advanced;
		btn_advanced->icon = advanced ? "up" : "down";
		pnl_advanced->visible = advanced;
		pnl_rotation->visible = pnl_session->visible = !advanced;
	}
	for (int i = 0; i < (int)thumbs.size(); ++i)
		if (control == thumbs[i])
		{
			auto picked = std::find(rotation.begin(), rotation.end(), i);
			if (picked == rotation.end())
				rotation.push_back(i);
			else
				rotation.erase(picked);
		}

	if (control == btn_start)
	{
		//--- We firstly save the options
		gameVar.sv_gameName = txt_gameName->text;
		gameVar.sv_password = txt_password->text;
		gameVar.sv_maxPlayer = spn_maxPlayer->value;
		gameVar.sv_port = spn_port->value;
		gameVar.sv_scoreLimit = spn_scoreLimit->value;
		gameVar.sv_winLimit = spn_winLimit->value;
		gameVar.sv_gameTimeLimit = (float)spn_timeLimit->value * 60;
		gameVar.sv_timeToSpawn = (float)spn_timeToSpawn->value;
		gameVar.sv_bots = std::min(spn_bots->value, spn_maxPlayer->value); // bots fill up to the player slots
		gameVar.sv_gamePublic = chk_public->check;
		gameVar.sv_enableKnives = chk_knives->check;
		gameVar.sv_enableShield = chk_shield->check;
		gameVar.sv_enableNuclear = chk_nukeBot->check;
		gameVar.sv_enableMinibot = chk_miniBot->check;
		// all four off: the fallback is still the knives (SecondaryMenu.h)
		gameVar.sv_enableSecondary = chk_knives->check || chk_shield->check || chk_nukeBot->check || chk_miniBot->check;
		gameVar.sv_friendlyFire = chk_ff->check;
		gameVar.sv_reflectedDamage = chk_ffReflect->check;
		gameVar.sv_autoBalance = chk_autoBalance->check;
		gameVar.sv_spawnType = 0; // regular map spawns; Ladder stays a console option (host-menu-requirements)
		gameVar.sv_forceRespawn = chk_forceRespawn->check;

		//--- We launch the server on the first map of the rotation, then add the others
		if (rotation.empty() && !mapNames.empty())
			rotation.push_back(0);
		for (int i = 0; i < (int)rotation.size(); ++i)
			console->sendCommand(CString(i == 0 ? "host " : "addmap ") + mapNames[rotation[i]]);
	}
}

void CHost::showModeFields()
{
	const GameMode& mode = gameMode(gameVar.sv_gameType);
	const bool ctf = mode.flags(), teams = mode.hostsTeamRules();
	spn_scoreLimit->visible = !ctf;
	spn_winLimit->visible = ctf;
	chk_ff->visible = chk_ffReflect->visible = chk_autoBalance->visible = teams;
}

void CHost::Validate(CControl * control)
{
	if (control->style == "EDIT")
		dksPlaySound(m_sfxClic, -1, 200);
}

void CHost::Paint(CControl* control)
{
	namespace k = ui::kit;
	const float R = k::R, x = (float)control->pos[0], y = (float)control->pos[1], w = (float)control->size[0], h = (float)control->size[1];
	const k::State state = menuManager.hoveringControl == control ? k::HOVER : k::NORMAL;
	if (control == instance)
	{
		k::pageTitle(lang::tr("lang_menu_hostGame"), lang::tr("lang_host_setUpAMatchChoose"), x, y);
		block(x, y + 167 * R, 430 * R, 503 * R, lang::tr("lang_host_match"));
		const float lx = x + 24 * R, ly = y + 245 * R;
		k::text(lang::tr("lang_browser_mode"), lx, ly, 22 * R);
		k::text(lang::tr(SCORE_LABELS[gameVar.sv_gameType]), lx, ly + 97 * R, 22 * R);
		k::text(lang::tr("lang_host_timeLimitMin"), lx, ly + 192 * R, 22 * R);
		const float sessionW = 406 * R, ax = x + 454 * R;
		if (advanced)
		{
			const float vw = (w - 454 * R - 74 * R) / 2, vx = ax + 24 * R, c2 = vx + vw + 26 * R;
			block(ax, y + 167 * R, w - 454 * R, 570 * R, lang::tr("lang_host_advancedSettings"));
			k::text(lang::tr("lang_host_ruleset"), vx, ly, 22 * R);
			k::text(lang::tr("lang_host_fillSlotsWithBots"), vx, ly + 98 * R, 22 * R);
			k::text(lang::tr("lang_host_respawnDelayS"), c2, ly + 98 * R, 22 * R);
			k::text(lang::tr("lang_host_serverPort"), c2, ly, 22 * R);
			k::text(lang::tr("lang_match_secondaryAbility"), vx, ly + 256 * R, 22 * R);
			if (gameMode(gameVar.sv_gameType).hostsTeamRules())
				k::text(lang::tr("lang_host_teamRules"), vx, ly + 356 * R, 22 * R);
		}
		else
		{
			block(ax, y + 167 * R, x + w - ax - 24 * R - sessionW, 503 * R, lang::tr("lang_host_mapRotation"));
			const float sx = x + w - sessionW;
			block(sx, y + 167 * R, sessionW, 503 * R, lang::tr("lang_host_session"));
			k::text(lang::tr("lang_host_gameName"), sx + 24 * R, ly, 22 * R);
			k::text(lang::tr("lang_host_maxPlayer"), sx + 24 * R, ly + 99 * R, 22 * R);
			k::text(lang::tr("lang_host_password"), sx + 24 * R, ly + 203 * R, 22 * R);
		}
		return;
	}
	for (int i = 0; i < (int)thumbs.size(); ++i)
		if (control == thumbs[i])
		{
			const int order = (int)(std::find(rotation.begin(), rotation.end(), i) - rotation.begin()) + 1;
			const bool picked = order <= (int)rotation.size();
			k::plate(x, y, w, h, state == k::HOVER ? k::RAISED : k::PANEL);
			if (picked)
				k::flat(x, y, 4 * R, h, k::AMBER);
			// the map's walls, fitted into the space above the name
			const float fw = w - 16 * R, fh = h - 37 * R, mw = (float)mapSizes[i][0], mh = (float)mapSizes[i][1];
			const float scale = std::min(fw / mw, fh / mh);
			k::imagePart(mapTextures[i], x + 8 * R + (fw - mw * scale) / 2, y + 5 * R + (fh - mh * scale) / 2, mw * scale, mh * scale, 0, 1 - mapCorners[i][1],
						 mapCorners[i][0], 1);
			k::text(mapNames[i].s, x + 11 * R, y + h - 28 * R, 21 * R);
			if (picked)
			{
				k::flat(x + w - 52 * R, y + 5 * R, 22 * R, 22 * R, k::AMBER);
				k::glyph("check", x + w - 50 * R, y + 7 * R, 18 * R, k::OIL);
				k::flat(x + w - 28 * R, y + 5 * R, 23 * R, 22 * R, k::AMBER);
				k::text(CString("%i", order).s, x + w - 16.5f * R, y + 4 * R, 21 * R, k::BODY_STRONG, k::OIL, k::CENTRE);
			}
			return;
		}
	const char* value = nullptr;
	if (control == fld_mode)
		value = lang::tr(MODES[gameVar.sv_gameType]);
	if (control == fld_ruleset)
		value = lang::tr(RULESETS[gameVar.sv_serverType]);
	if (value)
		k::field(value, x, y, w, h, state, k::FIELD_CYCLE);
}

#endif
