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

#include "AssetRegistry.h"
#include "FontCodes.h"
#include "Lang.h"
#ifndef CONSOLE
#include "Client.h"
#include "netPacket.h"
#include "Console.h"
#include "Helper.h"
#include "GameVar.h"
#include "Scene.h"
#include "CStatus.h"

#include "screengrab.h"
#	include "CMenuManager.h"
#	include "KeyManager.h"
#	include "ReportScreen.h"
#	include "UiGrid.h"
#	include "UiKit.h"
#	include <algorithm>

extern Scene * scene;

extern CControl * btn_resume;



//
// Constructeur
//
Client::Client(Game * pGame)
{
	requestedAdmin = false;
	wrongVersionReason = false;
	pendingVersionAccept = false;
	serverFrameID = 0;
	font = dkfCreateFont(bv2::assetPath("fonts/babo"));
	game = pGame;
	isRunning = false;
	needToShutDown = false;
	showMenu = true;
	isServer = false;
	isChattingTeam = false;
	isConnected = false;
	connectWait = 0;
	linkUp = false;
	gotGameState = false;

	proServer = false;

	m_sfxChat = dksCreateSoundFromFile(bv2::assetPath("sounds/Chat"), false);
	sfxHit = dksCreateSoundFromFile(bv2::assetPath("sounds/hit"), false);
	sfxShotyReload = dksCreateSoundFromFile(bv2::assetPath("sounds/shotgunReload"), false);
	m_sfxClic = dksCreateSoundFromFile(bv2::assetPath("sounds/Button"), false);
	m_sfxOver = dksCreateSoundFromFile(bv2::assetPath("sounds/ControlOver"), false);

	blink = 0;
	tex_screenHit = dktCreateTextureFromFile(bv2::assetPath("textures/screenHit"), DKT_FILTER_LINEAR);
	tex_grenadeLeft = dktCreateTextureFromFile(bv2::assetPath("textures/GrenadeIcon"), DKT_FILTER_TRILINEAR);
	tex_shotgunLeft = dktCreateTextureFromFile(bv2::assetPath("textures/CartridgeIcon"), DKT_FILTER_TRILINEAR);
	tex_molotovLeft = dktCreateTextureFromFile(bv2::assetPath("textures/molotovIcon"), DKT_FILTER_TRILINEAR);
	tex_blueFlag = dktCreateTextureFromFile(bv2::assetPath("textures/BlueFlag"), DKT_FILTER_TRILINEAR);
	tex_redFlag = dktCreateTextureFromFile(bv2::assetPath("textures/RedFlag"), DKT_FILTER_TRILINEAR);
	tex_crossHit = dktCreateTextureFromFile(bv2::assetPath("textures/CrossHit"), DKT_FILTER_LINEAR);
	hitIndicator = 0;

	// On hide la mouse
//	ShowCursor(FALSE);

	//--- Overall control
	clientRoot = new CControl();
	clientRoot->font = font;
	clientRoot->size.set(800,600);
	clientRoot->backColor.set(.3f,.5f,.8f);
	clientRoot->foreColor.set(1,1,1);
	clientRoot->textShadow = true;
	clientRoot->noFill = true;

	// The match menu (S11, S12): Paint lays it out on the grid each frame, from the left edge
	clientRoot->anchor = ui::ANCHOR_LEFT;
	clientRoot->wide = true;
	clientRoot->listener = this;
	btn_autoAssign = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), "", this, "BUTTON");
	btn_blueTeam = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), "", this, "BUTTON");
	btn_redTeam = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), "", this, "BUTTON");
	btn_spectator = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), "", this, "BUTTON");
	btn_disconnect = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), lang::tr("lang_disconnect"), this, "BUTTON");
	btn_disconnect->look = CControl::LOOK_DESTRUCTIVE;
	btn_mainMenu = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), lang::tr("lang_match_mainMenu"), this, "BUTTON");
	btn_close = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), "", this, "BUTTON");
	btn_close->look = CControl::LOOK_PRIMARY;
	btn_report = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), "", this, "BUTTON");
	btn_rules = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), "", this, "BUTTON");
	for (int i = 0; i < 8; ++i)
		btn_guns[i] = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), "", this, "BUTTON");
	for (int i = 0; i < 4; ++i)
		btn_meleeguns[i] = new CControl(clientRoot, CVector2i(0, 0), CVector2i(0, 0), "", this, "BUTTON");
	for (CControl* control : {btn_autoAssign, btn_blueTeam, btn_redTeam, btn_spectator, btn_report, btn_rules})
		control->noFill = true;
	for (int i = 0; i < 8; ++i)
		btn_guns[i]->noFill = true;
	for (int i = 0; i < 4; ++i)
		btn_meleeguns[i]->noFill = true;
	currentGun = btn_guns[gameVar.cl_primaryWeapon/*0*/];
	currentMelee = btn_meleeguns[gameVar.cl_secondaryWeapon/*0*/];

	reportScreen = std::make_unique<ReportScreen>();
	reportScreen->takeSnapshot = [this]
	{ return reportSnapshot(); };
	reportScreen->playSound = [this](bool click)
	{ dksPlaySound(click ? m_sfxClic : m_sfxOver, -1, 200); };

	btn_resume->enable = true;

	uniqueClientID = 0;

	isAdmin = false;

	autoBalanceTimer = 0;

	isDownloadingMap = false;
	timeSinseLastQMsg = 10.0f;
}

namespace
{
	const char* const GUN_MARKS[8] = {"weapon-smg", "weapon-shotgun", "weapon-sniper", "weapon-dual", "weapon-chain", "weapon-bazooka",
									  "weapon-photon", "weapon-flame"};
	const int GUNS[8] = {WEAPON_SMG, WEAPON_SHOTGUN, WEAPON_SNIPER, WEAPON_DUAL_MACHINE_GUN, WEAPON_CHAIN_GUN, WEAPON_BAZOOKA,
						 WEAPON_PHOTON_RIFLE, WEAPON_FLAME_THROWER};
	const char* const MELEE_MARKS[4] = {"weapon-knives", "weapon-nuclear", "weapon-shield", "weapon-minibot"};
	const int MELEES[4] = {WEAPON_KNIVES, WEAPON_NUCLEAR, WEAPON_SHIELD, WEAPON_MINIBOT};

	CString upper(const CString& text)
	{
		CString result("%s", text.s);
		bv2::upperFontText(result.s);
		return result;
	}

	void place(CControl* control, float x, float y, float w, float h)
	{
		control->localPos.set((int)x, (int)y);
		control->size.set((int)w, (int)h);
	}

	// A weapon row: the inset tile, the icon, the name and its rule; amber when picked
	void weaponRow(const char* mark, const CString& name, float x, float y, float w, bool picked, bool hot, bool off)
	{
		namespace k = ui::kit;
		const float R = k::R;
		if (hot)
			k::flat(x, y, w, 59 * R, k::RAISED, .83f);
		k::tile(x, y, 48 * R, picked);
		k::glyph(mark, x, y, 48 * R, off ? k::DIM : k::INK);
		k::text(upper(name).s, x + 64 * R, y + 8 * R, 34 * R, k::HEADING, picked ? k::AMBER : off ? k::DIM
																								  : k::INK);
		k::line(x + 64 * R, y + 47 * R, x + w, picked ? k::AMBER : k::STEEL);
	}

	// The corner actions' label (ROBO-150): 19 px at 1080p, never under 14 window pixels
	float cornerTextSize()
	{
		return std::max(19 * ui::kit::R, 14 * ui::kit::hair());
	}
	// Its 19 px icon, a 6 px gap and 5 px on each side
	float cornerWidth(const char* label)
	{
		return ui::kit::textWidth(label, cornerTextSize(), ui::kit::BODY_STRONG) + 35 * ui::kit::R;
	}
}

// What a report holds: names only, no slots and no address (ADR ROBO-150). Bots are listed: their tag is part of the name,
// and a player can type it too.
report::Snapshot Client::reportSnapshot() const
{
	report::Snapshot now;
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (game->players[i] && game->players[i] != game->thisPlayer)
			now.players.push_back(report::clean(game->players[i]->name.s));
	now.reporter = report::clean(game->thisPlayer ? game->thisPlayer->name.s : gameVar.cl_playerName.s);
	now.server = report::clean(gameVar.sv_gameName.s);
	now.map = report::clean(game->map ? game->map->mapName.s : "");
	now.time = report::utcTime(std::time(nullptr));
	return now;
}

void Client::Paint(CControl* control)
{
	namespace k = ui::kit;
	const float R = k::R, x = (float)control->pos[0], y = (float)control->pos[1], w = (float)control->size[0], h = (float)control->size[1];
	const bool hot = menuManager.hoveringControl == control && control->enable;
	if (control == clientRoot)
	{
		const float W = ui::gridWidth(), c = W / 2, width = std::min(W * .8f, 1752 * R), left = c - width / 2, gap = 56 * R;
		const float usable = width - 2 * gap, teamW = usable * .30f, mainW = usable * .38f, sideW = usable - teamW - mainW;
		const float mid = left + teamW + gap, right = mid + mainW + gap, top = 320 * R, start = 408 * R;
		CControl* teams[4] = {btn_autoAssign, btn_blueTeam, btn_redTeam, btn_spectator};
		for (int i = 0; i < 4; ++i)
			place(teams[i], left, start + (float)i * 69 * R, teamW, 57 * R);
		for (int i = 0; i < 8; ++i)
			place(btn_guns[i], mid, start + (float)i * 64 * R, mainW, 62 * R);
		// the secondaries the server allows close up (Game::update hides the others)
		for (int i = 0, row = 0; i < 4; ++i)
			if (btn_meleeguns[i]->visible)
				place(btn_meleeguns[i], right, start + (float)row++ * 64 * R, sideW, 62 * R);
		place(btn_disconnect, left, 985 * R, 211 * R, 61 * R);
		place(btn_mainMenu, c - 99 * R, 985 * R, 198 * R, 61 * R);
		place(btn_close, left + width - 231 * R, 985 * R, 231 * R, 61 * R);
		const float rulesW = cornerWidth(lang::tr("lang_match_playerRules")), reportW = cornerWidth(lang::tr("lang_match_reportPlayer"));
		const float rulesX = W - 48 * R - rulesW, dividerX = rulesX - 9 * R;
		place(btn_rules, rulesX, 24 * R, rulesW, 48 * R);
		place(btn_report, dividerX - 8 * R - reportW, 24 * R, reportW, 48 * R);

		// the live game dimmed under the menu
		k::flat(0, 0, W, ui::GRID_H, k::PANEL, .61f);
		k::text(upper(lang::tr(game->mode().title)).s, c, 90 * R, 80 * R, k::TITLE, k::INK, k::CENTRE, true);
		const CString map = game->map->author_name.isNull() ? CString("%s", game->map->mapName.s) : CString("%s", lang::format(lang::tr("lang_match_mapBy"), {{"map", game->map->mapName.s}, {"author", game->map->author_name.s}}).c_str());
		k::text(map.s, c, 178 * R, 27 * R, k::BODY_STRONG, k::INK, k::CENTRE, true);
		k::text(lang::tr(game->mode().description), c, 216 * R, 26 * R, k::BODY, k::INK, k::CENTRE, true);
		k::text(respawnLine().s, c, 254 * R, 26 * R, k::BODY_STRONG, k::INK, k::CENTRE, true);

		k::text(lang::tr("lang_team"), left, top, 37 * R, k::HEADING, k::INK, k::LEFT, true);
		if (!btn_autoAssign->enable)
			k::text(lang::tr("lang_match_joiningIsClosed"), left, top + 42 * R, 22 * R, k::BODY, k::DIM, k::LEFT, true);
		else if (gameVar.sv_autoBalance)
			k::text(lang::tr("lang_match_serverAutoBalancesTeams"), left, top + 42 * R, 22 * R, k::BODY, k::DIM, k::LEFT, true);
		k::text(lang::tr("lang_match_primaryWeapon"), mid, top, 37 * R, k::HEADING, k::INK, k::LEFT, true);
		k::text(lang::tr("lang_match_forYourNextSpawn"), mid, top + 42 * R, 22 * R, k::BODY, k::DIM, k::LEFT, true);
		k::text(lang::tr("lang_match_secondaryAbility"), right, top, 37 * R, k::HEADING, k::INK, k::LEFT, true);
		k::text(lang::tr("lang_match_forYourNextSpawn"), right, top + 42 * R, 22 * R, k::BODY, k::DIM, k::LEFT, true);

		k::flat(dividerX, 39.5f * R, std::max(R, k::hair()), 17 * R, k::DIM);
		k::flat(0, 956 * R, W, 124 * R, k::PANEL, .86f);
		k::line(0, 956 * R, W);
		return;
	}
	if (control == btn_close)
	{
		// RESUME and the menu key in a box on the right; drawn over the primary plate
		const CString key = keyManager.getKeyName(gameVar.k_menuAccess);
		const float kw = std::max(67 * R, k::textWidth(key.s, 23 * R, k::BODY_STRONG) + 16 * R), kx = x + w - 19 * R - kw;
		k::text(upper(lang::tr("lang_match_resume")).s, (x + kx) / 2, y + 13 * R, 36 * R, k::HEADING, k::OIL, k::CENTRE);
		k::border(kx, y + 13 * R, kw, 35 * R, k::OIL);
		k::text(key.s, kx + kw / 2, y + 15 * R, 23 * R, k::BODY_STRONG, k::OIL, k::CENTRE);
		return;
	}
	if (control == btn_report || control == btn_rules)
	{
		const k::Colour& ink = hot ? k::AMBER : k::INK;
		const char* mark = control == btn_report ? "report-player" : "player-rules";
		k::glyph(mark, x + 5 * R, y + (h - 19 * R) / 2 + R, 19 * R, k::OUTLINE);
		k::glyph(mark, x + 5 * R, y + (h - 19 * R) / 2, 19 * R, ink);
		const float size = cornerTextSize();
		k::text(lang::tr(control == btn_report ? "lang_match_reportPlayer" : "lang_match_playerRules"), x + 30 * R, y + h / 2 - .43f * size, size, k::BODY_STRONG, ink, k::LEFT, true);
		if (reportOrigin == control && reportScreen->focusShown && !reportScreen->isOpen())
		{
			k::border(x, y, w, h, k::AMBER);
			k::border(x + k::hair(), y + k::hair(), w - 2 * k::hair(), h - 2 * k::hair(), k::AMBER);
		}
		return;
	}
	const int team = game->thisPlayer ? game->thisPlayer->teamID : PLAYER_TEAM_SPECTATOR;
	const struct
	{
		CControl* button;
		const char* mark;
		const char* label;
		k::Colour colour;
		bool active;
	} teams[4] = {{btn_autoAssign, "team-auto-assign", lang::tr("lang_match_autoAssignTeam"), k::INK, false}, {btn_blueTeam, "team-join-blue", lang::tr("lang_match_joinBlueTeam"), k::BLUE, team == PLAYER_TEAM_BLUE}, {btn_redTeam, "team-join-red", lang::tr("lang_match_joinRedTeam"), k::RED, team == PLAYER_TEAM_RED}, {btn_spectator, "team-spectate", lang::tr("lang_match_spectate"), k::INK, team == PLAYER_TEAM_SPECTATOR}};
	for (const auto& row : teams)
		if (control == row.button)
		{
			const bool off = !control->enable;
			k::plate(x, y, w, h, row.active || hot ? k::RAISED : k::PANEL, &k::STEEL, off ? .76f : .94f);
			if (row.active)
				k::flat(x, y, 4 * R, h, k::AMBER);
			k::tile(x + 10 * R, y + 7 * R, 42 * R, row.active);
			// the balls keep their colours on the amber tile; the other two take the label's (ROBO-150)
			if (control == btn_blueTeam || control == btn_redTeam)
				k::image(k::texture((std::string("textures/ui/") + row.mark).c_str()), x + 15 * R, y + 12 * R, 32 * R, 32 * R, off ? .5f : 1);
			else
				k::glyph(row.mark, x + 15 * R, y + 12 * R, 32 * R, row.active ? k::OIL : off ? k::DIM
																							 : row.colour);
			k::text(upper(row.label).s, x + 64 * R, y + 11 * R, 33 * R, k::HEADING, off ? k::DIM : row.colour);
			return;
		}
	for (int i = 0; i < 8; ++i)
		if (control == btn_guns[i])
			weaponRow(GUN_MARKS[i], gameVar.weapons[GUNS[i]]->weaponName, x, y, w, currentGun == control, hot, !control->enable);
	for (int i = 0; i < 4; ++i)
		if (control == btn_meleeguns[i])
			weaponRow(MELEE_MARKS[i], gameVar.weapons[MELEES[i]]->weaponName, x, y, w, currentMelee == control, hot, !control->enable);
}

void Client::MouseEnter(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxOver, -1, 200);
	}
}


//
// Destructeur
//
Client::~Client()
{
	if (isConnected)
		gameVar.cl_matchMenuHint = false; // the HUD's match menu hint shows until the first match ends (ROBO-262)
	ZEVEN_SAFE_DELETE(clientRoot);
	dkfDeleteFont(&font);
	if (uniqueClientID) bb_clientDisconnect(uniqueClientID);
	ZEVEN_SAFE_DELETE(game);
	chatMessages.clear();
	eventMessages.clear();
	dksDeleteSound(sfxHit);
	dksDeleteSound(m_sfxChat);
	dksDeleteSound(sfxShotyReload);
	dksDeleteSound(m_sfxClic);
	dksDeleteSound(m_sfxOver);
	dktDeleteTexture(&tex_screenHit);
	dktDeleteTexture(&tex_grenadeLeft);
	dktDeleteTexture(&tex_molotovLeft);
	dktDeleteTexture(&tex_blueFlag);
	dktDeleteTexture(&tex_redFlag);
	dktDeleteTexture(&tex_crossHit);
	dktDeleteTexture(&tex_shotgunLeft);

	btn_resume->enable = false;
}



//
// Pour l'updater
//
void Client::update(float delay)
{
  int i;
	status->processQueue();

	if (isRunning)
	{
		if (game)
		{
			if (game->voting.votingInProgress && game->thisPlayer)
			{
				if (!game->voting.voted && !(menuManager.root && menuManager.root->visible) && !showMenu)
				{
					if (dkiGetState(DIK_F1) == DKI_DOWN)
					{
						game->voting.voted = true;
						net_clsv_vote vote;
						vote.value = true;
						vote.playerID = game->thisPlayer->playerID;
						bb_clientSend(uniqueClientID, (char*)(&vote), sizeof(net_clsv_vote), NET_CLSV_VOTE);
					}
					else if (dkiGetState(DIK_F2) == DKI_DOWN)
					{
						game->voting.voted = true;
						net_clsv_vote vote;
						vote.value = false;
						vote.playerID = game->thisPlayer->playerID;
						bb_clientSend(uniqueClientID, (char*)(&vote), sizeof(net_clsv_vote), NET_CLSV_VOTE);
					}
				}
			}
		}

		if (autoBalanceTimer > 0)
		{
			autoBalanceTimer -= delay;
			if (autoBalanceTimer < 0) autoBalanceTimer = 0;
		}

		timeSinseLastQMsg += delay;

      // Enable you to set the maximum number of players allowed to be playing         
      bool bEnableJoin = true;
         if (gameVar.sv_maxPlayerInGame != 0)
         {
	      int nbPlayer = 0;
	      for (i=0;i<MAX_PLAYER;++i)
	      {
            if ((game->players[i]) && 
                ((game->players[i]->teamID == PLAYER_TEAM_BLUE)||(game->players[i]->teamID == PLAYER_TEAM_RED)))
		      {
			      nbPlayer++;
		      }
	      }

         // Check if we are allowed to join the game
         if ((nbPlayer >= gameVar.sv_maxPlayerInGame) &&  (game->thisPlayer->teamID == PLAYER_TEAM_SPECTATOR))
            {
            bEnableJoin = false;
            }
         }
      
      // Disable joining
      if (bEnableJoin)
         {
         btn_autoAssign->enable = true;
		   btn_blueTeam->enable =  !gameVar.sv_autoBalance;
		   btn_redTeam->enable =  !gameVar.sv_autoBalance;
         }
      else
         {
         btn_autoAssign->enable = false;
		   btn_blueTeam->enable   = false;
		   btn_redTeam->enable    = false;
         }

		blink += delay;
		while (blink >= .5f) blink -= .5f;
		hitIndicator -= delay;
		if (hitIndicator < 0) hitIndicator = 0;

		if (game->thisPlayer)
		{
			if (dkiGetState(DKI_MOUSE_BUTTON1) == DKI_UP)
				game->thisPlayer->initedMouseClic = false;
		}
		game->showMenu = showMenu;

		// On update le client
		int result = bb_clientUpdate(uniqueClientID, delay, UPDATE_SEND_RECV);
		console->debugBBNET(true, false);
		if (gameVar.c_netlog)
		{
			// Log each change of the BaboNet connect state (0 = connecting, 1 = error, 2 = closed, 3 = up)
			static unsigned long s_netlogClient = 0;
			static int s_netlogResult = -1;
			if (uniqueClientID != s_netlogClient)
			{
				s_netlogClient = uniqueClientID;
				s_netlogResult = -1;
			}
			if (result != s_netlogResult && (result != 0 || !isConnected))
			{
				s_netlogResult = result;
				if (result == 1)
					console->add(CString("[net] bb_clientUpdate -> 1 ERROR: %s", bb_clientGetLastError(uniqueClientID)));
				else
					console->add(CString("[net] bb_clientUpdate -> %i (0 connecting, 2 closed by server, 3 link up) target=%s msg=\"%s\"",
						result, server_ip.s, bb_clientGetLastMessage(uniqueClientID)));
			}
		}
		if (result == 1)
		{
			// Une erreur !!! On arrête tout !!!
			console->add(CString("\x3> Error : %s", bb_clientGetLastError(uniqueClientID)));
			needToShutDown = true;
			status->set(CStatus::ONLINE);
		//	scene->menu->currentMenu = MENU_CONNECTION_FAILED;
		}
		else if (result == 2)
		{
			// Le server a foutu le CAMP !
			console->add(CString("\x3> ") + gameVar.lang_serverDisconnected);
			needToShutDown = true;
			status->set(CStatus::ONLINE);
		//	scene->menu->currentMenu = MENU_SERVER_SHUTDOWN;
		}
		else if (result == 3)
			linkUp = true;

		// Si on pèse sur T, on tombe en mode chatting
		/*if(game->roundState != GAME_PLAYING)
		{
			console->unlock();
			chatting.loseFocus();
		}
		else */
		if (!(menuManager.root && menuManager.root->visible) && !showMenu)
		{
			if (!console->isActive() && dkiGetState(gameVar.k_chatAll) == DKI_DOWN && !chatting.haveFocus())
			{
				isChattingTeam = false;
				console->lock();
				chatting.giveFocus();
			}
			if (!console->isActive() && dkiGetState(gameVar.k_chatTeam) == DKI_DOWN && !chatting.haveFocus())
			{
				isChattingTeam = true;
				console->lock();
				chatting.giveFocus();
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg01) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg01.s[1]));
				if(gameVar.cl_qMsg01.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg02) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg02.s[1]));
				if(gameVar.cl_qMsg02.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg03) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg03.s[1]));
				if(gameVar.cl_qMsg03.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg04) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg04.s[1]));
				if(gameVar.cl_qMsg04.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg05) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg05.s[1]));
				if(gameVar.cl_qMsg05.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg06) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg06.s[1]));
				if(gameVar.cl_qMsg06.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg07) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg07.s[1]));
				if(gameVar.cl_qMsg07.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg08) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg08.s[1]));
				if(gameVar.cl_qMsg08.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg09) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg09.s[1]));
				if(gameVar.cl_qMsg09.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}
			if((timeSinseLastQMsg >= MIN_TIME_BETWEEN_QMSG) && !console->isActive() && dkiGetState(gameVar.k_qMsg10) == DKI_DOWN && !chatting.haveFocus())
			{
				CString msg("%s", &(gameVar.cl_qMsg10.s[1]));
				if(gameVar.cl_qMsg10.s[0] == 'a')
					this->sayall(msg);
				else
					this->sayteam(msg);
				timeSinseLastQMsg = 0.0f;
			}

			// Si on est entrein de chatter et qu'on pèse sur Enter on send le chat
			if (chatting.isActivated())
			{
				if (isChattingTeam)
					sayteam(chatting.s);
				else
					sayall(chatting.s);
				chatting.clear();
				chatting.loseFocus();
				console->unlock();
			}
		}

		// On recv les messages
		char * buffer;
		int messageID;
		int size;
		while ((buffer = bb_clientReceive(uniqueClientID, &messageID, &size)))
		{
			// On gère les messages reçu
			recvPacket(buffer, size, messageID);
		}

		// Si on fait Esc, on spawn un menu
		// The report and rules dialogs take every key while they show (ROBO-150)
		if (!showMenu)
		{
			reportScreen->flow.close();
			reportScreen->focusShown = false;
		}
		const bool reporting = reportScreen->isOpen();
		if (dkiGetState(gameVar.k_menuAccess) == DKI_DOWN && !reporting && !console->isActive() && isConnected && !(menuManager.root && menuManager.root->visible))
		{
			if (!chatting.haveFocus())
			{
				showMenu = !showMenu;
			}
			else
			{
				chatting.clear();
				chatting.loseFocus();
				console->unlock();
			}
		}

		// Screenshot (P) and stats (L) save to the pictures folder (ROBO-398)
		if (dkiGetState(gameVar.k_screenShot) == DKI_DOWN && !reporting && !console->isActive() && !chatting.haveFocus() && isConnected && !(menuManager.root && menuManager.root->visible))
		{
      SaveScreenGrabAuto();
		}

		if (dkiGetState(gameVar.k_stats) == DKI_DOWN && !reporting && !console->isActive() && !chatting.haveFocus() && isConnected && !(menuManager.root && menuManager.root->visible))
		{
      SaveStatsAuto();
		}

		// On gère le menu (important, toujours tester si la console est là ou pas)
		if (showMenu && !console->isActive() && isConnected)
		{
			if (reporting)
			{
				menuManager.hoveringControl = nullptr; // nothing under the dialog lights up
				reportScreen->update(gameVar.k_menuAccess);
			}
			else
			{
				if (dkiGetState(DKI_MOUSE_BUTTON1) == DKI_DOWN)
					reportScreen->focusShown = false;
				if (reportOrigin && reportScreen->focusShown && dkiGetState(DIK_RETURN) == DKI_DOWN)
					openReportDialog(reportOrigin);
				else
					menuManager.update(delay, clientRoot);
			}
//			clientRoot->update(delay);
		}
	}

	// On update le jeu (Ça c'est autant client que server side)
	if (game) game->update(delay);

	// On update les chat messages
	for (i=0;i<(int)chatMessages.size();++i)
	{
		if ((int)chatMessages.size() - i > 5 && chatMessages[i].duration > 1) chatMessages[i].duration = 1;
		chatMessages[i].duration -= delay;
		if (chatMessages[i].duration <= 0)
		{
			chatMessages.erase(chatMessages.begin() + i);
			i--;
		}
	}
	for (i=0;i<(int)eventMessages.size();++i)
	{
		if ((int)eventMessages.size() - i > 5 && eventMessages[i].duration > 1) 
		{
			eventMessages.erase(eventMessages.begin() + i);
			i--;
			continue;
		}
		eventMessages[i].duration -= delay;
		if (eventMessages[i].duration <= 0)
		{
			eventMessages.erase(eventMessages.begin() + i);
			i--;
		}
	}

	// On update le client une dernière fois
	int result = bb_clientUpdate(uniqueClientID, delay, UPDATE_SEND_RECV);
	console->debugBBNET(true, false);
	if (result == 1)
	{
		// Une erreur !!! On arrête tout !!!
		console->add(CString("\x3> Error : %s", bb_clientGetLastError(uniqueClientID)));
		needToShutDown = true;
	}
	else if (result == 2)
	{
		// Le server a foutu le CAMP !
		console->add(CString("\x3> ") + gameVar.lang_serverDisconnected);
		needToShutDown = true;
	}
	else if (result == 3)
		linkUp = true;
	else if (!linkUp)
		connectWait += delay;
	if (!linkUp && connectWait > CONNECT_TIMEOUT && !needToShutDown)
	{
		// a blocked or silent address never answers the connect, and the client would wait forever
		console->add(CString("\x3> Error : the server did not answer in %i seconds", (int)CONNECT_TIMEOUT));
		needToShutDown = true;
	}

	if (game)
	{
		if (game->map)
		{
			{
				CVector3f listenerForward(0, 0, 1), listenerUp(0, 1, 0);
				dksSet3DListenerAttributes(&game->map->camPos, 0, &listenerForward, &listenerUp);
			}
			dksUpdate();
		}
	}
}

// Opens what the corner action names; the dialog keeps the menu up until it closes
void Client::openReportDialog(CControl* origin)
{
	reportOrigin = origin;
	if (origin == btn_report)
		reportScreen->openReport();
	else
		reportScreen->openRules();
}

void Client::Click(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxClic, -1, 200);
	}

	if (control == btn_mainMenu)
	{
		// On show les menus
		if (menuManager.root)
		{
			menuManager.root->visible = true;
			showMenu = false;
		}
//		scene->menu->isShowing = true;
//		scene->menu->currentMenu = MENU_MAIN;
		if (writting) writting->loseFocus();
		return;
	}
	if (control == btn_disconnect)
	{
		needToShutDown = true;
		return;
	}
	if (control == btn_close)
	{
		showMenu = false;
		return;
	}
	if (control == btn_report || control == btn_rules)
	{
		openReportDialog(control);
		return;
	}
	if (control == btn_autoAssign)
	{
		// On auto assign un team, yup bitch
		if (game->thisPlayer)
		{
			// On le dit au server qu'on change de state!
			// En fait, on le demannnnde au server, lui va décider si t'as le droit ou pas
			net_clsv_svcl_team_request teamRequest;
			teamRequest.playerID = game->thisPlayer->playerID;
			teamRequest.teamRequested = PLAYER_TEAM_AUTO_ASSIGN;
			bb_clientSend(uniqueClientID, (char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST);
			showMenu = false;
			game->map->introAnim = game->map->introAnimLenght;
		}
		return;
	}
	if (control == btn_blueTeam && !gameVar.sv_autoBalance)
	{
		if (game->thisPlayer)
		{
			// On le dit au server qu'on change de state!
			// En fait, on le demannnnde au server, lui va décider si t'as le droit ou pas
			net_clsv_svcl_team_request teamRequest;
			teamRequest.playerID = game->thisPlayer->playerID;
			teamRequest.teamRequested = PLAYER_TEAM_BLUE;
			bb_clientSend(uniqueClientID, (char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST);
			showMenu = false;
			game->map->introAnim = game->map->introAnimLenght;
		}
		return;
	}
	if (control == btn_redTeam && !gameVar.sv_autoBalance)
	{
		if (game->thisPlayer)
		{
			// On le dit au server qu'on change de state!
			// En fait, on le demannnnde au server, lui va décider si t'as le droit ou pas
			net_clsv_svcl_team_request teamRequest;
			teamRequest.playerID = game->thisPlayer->playerID;
			teamRequest.teamRequested = PLAYER_TEAM_RED;
			bb_clientSend(uniqueClientID, (char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST);
			showMenu = false;
			game->map->introAnim = game->map->introAnimLenght;
		}
		return;
	}
	if (control == btn_spectator)
	{
		if (game->thisPlayer)
		{
			// On le dit au server qu'on change de state!
			// En fait, on le demannnnde au server, lui va décider si t'as le droit ou pas
			net_clsv_svcl_team_request teamRequest;
			teamRequest.playerID = game->thisPlayer->playerID;
			teamRequest.teamRequested = PLAYER_TEAM_SPECTATOR;
			bb_clientSend(uniqueClientID, (char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST);
			showMenu = false;
			game->map->introAnim = game->map->introAnimLenght;
		}
		return;
	}
	if (control == btn_guns[0])
	{
		currentGun = btn_guns[0];
		game->thisPlayer->nextSpawnWeapon = WEAPON_SMG;
		if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
		{
			showMenu = false;
		}
		return;
	}
	if (control == btn_guns[1])
	{
		currentGun = btn_guns[1];
		game->thisPlayer->nextSpawnWeapon = WEAPON_SHOTGUN;
		if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
		{
			showMenu = false;
		}
		return;
	}
	if (control == btn_guns[2])
	{
		currentGun = btn_guns[2];
		game->thisPlayer->nextSpawnWeapon = WEAPON_SNIPER;
		if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
		{
			showMenu = false;
		}
		return;
	}
	if (control == btn_guns[3])
	{
		currentGun = btn_guns[3];
		game->thisPlayer->nextSpawnWeapon = WEAPON_DUAL_MACHINE_GUN;
		if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
		{
			showMenu = false;
		}
		return;
	}
	if (control == btn_guns[4])
	{
		currentGun = btn_guns[4];
		game->thisPlayer->nextSpawnWeapon = WEAPON_CHAIN_GUN;
		if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
		{
			showMenu = false;
		}
		return;
	}
	if (control == btn_guns[5])
	{
		currentGun = btn_guns[5];
		game->thisPlayer->nextSpawnWeapon = WEAPON_BAZOOKA;
		if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
		{
			showMenu = false;
		}
		return;
	}
	if (control == btn_guns[6])
	{
		currentGun = btn_guns[6];
		game->thisPlayer->nextSpawnWeapon = WEAPON_PHOTON_RIFLE;
		if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
		{
			showMenu = false;
		}
		return;
	}
	if (control == btn_guns[7])
	{
		currentGun = btn_guns[7];
		game->thisPlayer->nextSpawnWeapon = WEAPON_FLAME_THROWER;
		if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
		{
			showMenu = false;
		}
		return;
	}
	if (control == btn_meleeguns[0])
	{
		if (game->thisPlayer)
		{
			currentMelee = btn_meleeguns[0];
			game->thisPlayer->nextMeleeWeapon = WEAPON_KNIVES;
			if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
			{
				showMenu = false;
			}
		}
		return;
	}
	if (control == btn_meleeguns[1])
	{
		if (game->thisPlayer)
		{
			currentMelee = btn_meleeguns[1];
			game->thisPlayer->nextMeleeWeapon = WEAPON_NUCLEAR;
			if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
			{
				showMenu = false;
			}
		}
		return;
	}
	if (control == btn_meleeguns[2])
	{
		if (game->thisPlayer)
		{
			currentMelee = btn_meleeguns[2];
			game->thisPlayer->nextMeleeWeapon = WEAPON_SHIELD;
			if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
			{
				showMenu = false;
			}
		}
		return;
	}
		if (control == btn_meleeguns[3])
		{
			if (game->thisPlayer)
			{
				currentMelee = btn_meleeguns[3];
				game->thisPlayer->nextMeleeWeapon = WEAPON_MINIBOT;
				if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
				{
					showMenu = false;
				}
			}
			return;
		}
}



//
// Pour gèrer les events de son menu
//
/*
void Client::onClick(Control * control)
{
	if (control == btn_mainMenu)
	{
		// On show les menus
		clientRoot->visible = true;
//		scene->menu->isShowing = true;
//		scene->menu->currentMenu = MENU_MAIN;
		if (writting) writting->loseFocus();
		return;
	}
	if (control == btn_disconnect)
	{
		needToShutDown = true;
		return;
	}
	if (control == btn_autoAssign)
	{
		// On auto assign un team, yup bitch
		if (game->thisPlayer)
		{
			// On le dit au server qu'on change de state!
			// En fait, on le demannnnde au server, lui va décider si t'as le droit ou pas
			net_clsv_svcl_team_request teamRequest;
			teamRequest.playerID = game->thisPlayer->playerID;
			teamRequest.teamRequested = PLAYER_TEAM_AUTO_ASSIGN;
			bb_clientSend(uniqueClientID, (char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST);
			showMenu = false;
		}
		return;
	}
	if (control == btn_blueTeam)
	{
		if (game->thisPlayer)
		{
			// On le dit au server qu'on change de state!
			// En fait, on le demannnnde au server, lui va décider si t'as le droit ou pas
			net_clsv_svcl_team_request teamRequest;
			teamRequest.playerID = game->thisPlayer->playerID;
			teamRequest.teamRequested = PLAYER_TEAM_BLUE;
			bb_clientSend(uniqueClientID, (char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST);
			showMenu = false;
		}
		return;
	}
	if (control == btn_redTeam)
	{
		if (game->thisPlayer)
		{
			// On le dit au server qu'on change de state!
			// En fait, on le demannnnde au server, lui va décider si t'as le droit ou pas
			net_clsv_svcl_team_request teamRequest;
			teamRequest.playerID = game->thisPlayer->playerID;
			teamRequest.teamRequested = PLAYER_TEAM_RED;
			bb_clientSend(uniqueClientID, (char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST);
			showMenu = false;
		}
		return;
	}
	if (control == btn_spectator)
	{
		if (game->thisPlayer)
		{
			// On le dit au server qu'on change de state!
			// En fait, on le demannnnde au server, lui va décider si t'as le droit ou pas
			net_clsv_svcl_team_request teamRequest;
			teamRequest.playerID = game->thisPlayer->playerID;
			teamRequest.teamRequested = PLAYER_TEAM_SPECTATOR;
			bb_clientSend(uniqueClientID, (char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST);
			showMenu = false;
		}
		return;
	}
	for (int i=0;i<6;++i)
	{
		if (control == btn_guns[i])
		{
			if (game->thisPlayer)
			{
				currentGun =	i;
				game->thisPlayer->nextSpawnWeapon = i;
				if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
				{
					showMenu = false;
				}
			}
			return;
		}
	}
}*/



//
// Pour rejoindre un server
//
int Client::join(CString IPAddress, int port, CString password)
{
	server_ip = IPAddress;
	m_password = password;
	m_password.resize(15);
	uniqueClientID = bb_clientConnect(IPAddress.s, port);
	isRunning = true;
	return 1;
}



//
// Pour printer un chat message sur l'écran
//
void Client::printMessage(CString message)
{
}



//
// Pour chatter
//
void Client::sayall(CString message)
{
	if (message.isNull()) return;
	if (game && isRunning)
	{
		if (game->thisPlayer)
		{
			// On send ça sur la network oui messieur
			net_clsv_svcl_chat chat_message;

		//	chat_message.fromID = game->thisPlayer->playerID;
			chat_message.teamID = PLAYER_TEAM_SPECTATOR - 1; // All player!

			// On insert la couleur dépendament du team 
			// (une fois apres le nom du joueur, parce que ce dernier a surement 
			// mis plein de caractères de couleurs)
			message.insert(" : \x8", 0);

			// On insert le nom du joueur
			message.insert(game->thisPlayer->name.s, 0);

			// On insert son état (mort)
			if (game->thisPlayer->status == PLAYER_STATUS_DEAD && game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR)
			{
				message.insert(gameVar.lang_dead.s, 0);
			}

			// On insert la couleur dépendament du team
			switch (game->thisPlayer->teamID)
			{
			case PLAYER_TEAM_SPECTATOR:
				message.insert(CString("\x8(%s)", gameVar.lang_spectator.s).s, 0);
				break;
			case PLAYER_TEAM_BLUE:
				message.insert("{\x1 ", 0);
				break;
			case PLAYER_TEAM_RED:
				message.insert("}\x4 ", 0);
				break;
			}

			// Si le message est trop grand, on le resize
			if (message.len() > 49+80) message.resize(49+80);

			// Voilà, on copie le finale
			memcpy(chat_message.message, message.s, sizeof(char) * (message.len() + 1));

			// Voilà, on send ça sur le network!
			bb_clientSend(uniqueClientID, (char*)&chat_message, sizeof(net_clsv_svcl_chat), NET_CLSV_SVCL_CHAT);
		}
	}
}

void Client::sayteam(CString message)
{
	if (message.isNull()) return;
	if (game && isRunning)
	{
		if (game->thisPlayer)
		{
			// On send ça sur la network oui messieur
			net_clsv_svcl_chat chat_message;

		//	chat_message.fromID = game->thisPlayer->playerID;
			chat_message.teamID = game->thisPlayer->teamID;

			// On insert la couleur dépendament du team 
			// (une fois apres le nom du joueur, parce que ce dernier a surement 
			// mis plein de caractères de couleurs)
			message.insert(" : \x8", 0);

			// On insert le nom du joueur
			message.insert(game->thisPlayer->name.s, 0);

			// La couleur de son nom
			switch (game->thisPlayer->teamID)
			{
			case PLAYER_TEAM_SPECTATOR:
				message.insert("\x8", 0);
				break;
			case PLAYER_TEAM_BLUE:
				message.insert("\x1", 0);
				break;
			case PLAYER_TEAM_RED:
				message.insert("\x4", 0);
				break;
			}

			// C'est un team message
			message.insert(CString("(%s)", gameVar.lang_team.s).s, 0);

			if (game->thisPlayer->teamID != PLAYER_TEAM_SPECTATOR) 
			{
				// On insert son état (mort)
				if (game->thisPlayer->status == PLAYER_STATUS_DEAD)
				{
					message.insert(gameVar.lang_dead.s, 0);
				}
			}

			// On insert la couleur dépendament du team
			switch (game->thisPlayer->teamID)
			{
			case PLAYER_TEAM_SPECTATOR:
				message.insert(CString("\x8(%s)", gameVar.lang_spectator.s).s, 0);
				break;
			case PLAYER_TEAM_BLUE:
				message.insert("{\x1 ", 0);
				break;
			case PLAYER_TEAM_RED:
				message.insert("}\x4 ", 0);
				break;
			}

			// Si le message est trop grand, on le resize
			if (message.len() > 49+80) message.resize(49+80);

			// Voilà, on copie le finale
			memcpy(chat_message.message, message.s, sizeof(char) * (message.len() + 1));

			// Voilà, on send ça sur le network!
			bb_clientSend(uniqueClientID, (char*)&chat_message, sizeof(net_clsv_svcl_chat), NET_CLSV_SVCL_CHAT);
		}
	}
}

#endif


