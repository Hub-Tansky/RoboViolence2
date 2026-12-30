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
#include "Lang.h"

#ifndef CONSOLE

#include "CMainTab.h"
#	include "Dialog.h"
#	include "CMenuManager.h"
#	include "Console.h"
#	include "CMaster.h"
#	include "CCurl.h"
#	include "Scene.h"
#	include "UiGrid.h"
#	include "UiKit.h"
#	include "ReleaseVersion.h"
#	include "Autotest.h"

#	include <chrono>
#	include <fstream>
#	include <iterator>

CControl * btn_resume;

extern Scene* scene;
extern roboviolence2::Autotest* autotest; // main.cpp: the running --autotest, or null

CMainTab::CMainTab(CControl * in_parent)
{
	m_sfxClic = dksCreateSoundFromFile(bv2::assetPath("sounds/Button"), false);
	m_sfxOver = dksCreateSoundFromFile(bv2::assetPath("sounds/ControlOver"), false);

	parent = in_parent;
	loadBackground();

	// Pages snap below this anchor, under the title band (ROBO-263)
	pageAnchor = new CControl(parent, CVector2i(ui::kit::pageLeft(), ui::kit::PAGE_TOP), CVector2i(0, 0), "", this, "LABEL");
	pageAnchor->visible = false;

	profile = new CProfile(in_parent, pageAnchor);
	browser = new CBrowser(in_parent, pageAnchor);
	host = new CHost(in_parent, pageAnchor);
	editor = new CEditor(in_parent, pageAnchor);
	option = new COption(in_parent, pageAnchor);
	welcome = new CWelcome(in_parent, pageAnchor);
	for (CControl* page : {option->instance, profile->instance, host->instance, editor->instance, welcome->instance})
		page->noFill = true;

	// Resume sits in the footer while a game runs (Client.cpp enables it)
	btn_resume = new CControl(parent, CVector2i(0, 0), CVector2i((int)(198 * ui::kit::R), (int)(55 * ui::kit::R)), lang::tr("lang_menu_resumeGame"), this, "BUTTON");
	btn_resume->look = CControl::LOOK_PRIMARY;
	btn_resume->enable = false;

	//--- The tabs, centred under the title as in round 7: widths follow the labels, one gap between them
	const char* labels[6] = {lang::tr("lang_menu_gameBrowser"), lang::tr("lang_menu_appearance"), lang::tr("lang_options"), lang::tr("lang_menu_hostGame"), lang::tr("lang_menu_mapEditor"), lang::tr("lang_quit")};
	CControl** tabs[6] = {&btn_browser, &btn_profile, &btn_option, &btn_create, &btn_editor, &btn_quit};
	const float size = 34 * ui::kit::R, padding = 9 * ui::kit::R, gap = 22 * ui::kit::R;
	float widths[6], total = 5 * gap;
	for (int i = 0; i < 6; ++i)
	{
		widths[i] = ui::kit::textWidth(labels[i], size, ui::kit::HEADING) + 2 * padding;
		total += widths[i];
	}
	float at = ui::LEGACY_W / 2 - total / 2;
	for (int i = 0; i < 6; ++i)
	{
		*tabs[i] = new CControl(parent, CVector2i((int)at, (int)(108 * ui::kit::R)), CVector2i((int)widths[i], (int)(51 * ui::kit::R)), labels[i], this, "BUTTON");
		(*tabs[i])->look = CControl::LOOK_TAB;
		at += widths[i] + gap;
	}

	profile->setVisible(false);
	browser->setVisible(false);
	host->setVisible(false);
	editor->setVisible(false);
	option->setVisible(false);
	welcome->setVisible(false);

	current = 0;
	lastButtonPress = 0;
	timeBrowseDelay = 0;
	// the menu opens on the Game Browser (ADR 0043), after the Welcome page on the first 3 runs
	if (gameVar.cl_welcomeRuns < 3 && !autotest)
	{
		++gameVar.cl_welcomeRuns;
		showTab(nullptr, welcome);
	}
	else
		showBrowser();
}

void CMainTab::showTab(CControl* button, CPanel* tab)
{
	if (current) current->setVisible(false);
	current = tab;
	if (lastButtonPress) lastButtonPress->enable = true;
	if (button)
		button->enable = false;
	lastButtonPress = button;
	current->setVisible(true);
}


void CMainTab::showBrowser()
{
	showTab(btn_browser, browser);
	// Every opening of the tab lists the games, like Refresh (ROBO-217); before, only the first one did
	timeBrowseDelay = 2;
	browser->sinceRefresh = 0; // now, not with the request: the old "No servers found." would flash (ROBO-455)
}

void CMainTab::recreateHost()
{
	delete host;
	host = new CHost(parent, pageAnchor);
	host->setVisible(false);
}

// "Starry Night 2" by The Tella Team, CC0 1.0: https://www.tella.com/animated-background
void CMainTab::loadBackground()
{
	std::ifstream file(bv2::assetPath("videos/menu-background"), std::ios::binary);
	const std::string video((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	for (size_t at = video.find("\xFF\xD8\xFF"); at != std::string::npos; at = video.find("\xFF\xD8\xFF", at + 1)) // a JPEG starts
		frameStarts.push_back((long)at);
}

void CMainTab::renderBackground(float x, float y, float w, float h)
{
	const int count = (int)frameStarts.size();
	if (!count)
		return;
	if (nextFrame.valid() && nextFrame.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
	{
		bv2::DecodedImage image = nextFrame.get();
		if (!image.pixels.empty())
			dktCreateTextureFromBuffer(&frameTexture, image.pixels.data(), image.width, image.height, image.bytesPerPixel, DKT_FILTER_LINEAR);
	}
	const auto now = std::chrono::steady_clock::now().time_since_epoch();
	const int due = autotest ? 0 : (int)(std::chrono::duration_cast<std::chrono::milliseconds>(now).count() / 40 % count); // screenshots need one frame
	if (!nextFrame.valid() && due != frame)
	{
		frame = due;
		nextFrame = std::async(std::launch::async, [path = bv2::assetPath("videos/menu-background"), start = frameStarts[due]]
							   {
			bv2::DecodedImage image;
			bv2::decodeImageFile(path, image, start);
			return image; });
	}
	ui::kit::image(frameTexture, x, y, w, h);
}

void CMainTab::renderShell()
{
	namespace k = ui::kit;
	const float W = ui::gridWidth(), H = ui::GRID_H, R = k::R;
	if (scene->client)
	{
		k::flat(0, 0, W, H, k::PANEL, .63f); // over the live game
		k::flat(0, 0, W, 179 * R, k::PANEL, .91f);
		k::flat(0, 992 * R, W, H - 992 * R, k::RAISED);
	}
	else
	{
		// 16:9, covering the grid, also under the title band and the footer
		k::flat(0, 0, W, H, k::PANEL);
		const float w = W / H > 16.f / 9 ? W : H * 16 / 9, h = w * 9 / 16;
		renderBackground((W - w) / 2, (H - h) / 2, w, h);
	}
	k::line(0, 178 * R, W);

	// footer: the version on the right of the content column, Resume on its left while a game runs
	const float width = std::min(W - 180 * R, 1540 * R), left = (W - width) / 2;
	if (current && current->statusLine)
	{
		if (scene->client)
			k::flat(0, 950 * R, W, 42 * R, k::PANEL, .94f);
		k::text(current->statusLine, left, 956 * R, 23 * R, k::BODY_STRONG);
	}
	k::line(0, 992 * R, W);
	k::text(lang::format(gameVar.lang_version.s, {{"version", g_releaseVersion}}).c_str(), left + width, 1020 * R, 22 * R, k::BODY, k::DIM, k::RIGHT);
	btn_resume->localPos.set((int)(left - ui::shift(ui::ANCHOR_CENTRE)), (int)(1007 * R));
	btn_resume->visible = btn_resume->enable;
	if (current && current->action)
		current->action->localPos.set(btn_resume->localPos[0] + (btn_resume->visible ? k::u(215) : 0), btn_resume->localPos[1]);
	if (current && current->action && current->secondaryAction)
		current->secondaryAction->localPos.set(current->action->localPos[0] + current->action->size[0] + k::u(17), btn_resume->localPos[1]);
}

CMainTab::~CMainTab()
{
	dktDeleteTexture(&frameTexture);
	dksDeleteSound(m_sfxClic);
	dksDeleteSound(m_sfxOver);
}


void CMainTab::MouseEnter(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxOver, -1, 200);
	}
}
void CMainTab::MouseLeave(CControl * control)
{
}
void CMainTab::MouseDown(CControl * control)
{
}
void CMainTab::MouseUp(CControl * control)
{
}
void CMainTab::MouseMove(CControl * control)
{
}
void CMainTab::Click(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxClic, -1, 200);
	}
	/*if (control == btn_userLogin)
	{
		if (current) current->setVisible(false);
		current = userLogin;
		lastButtonPress->enable = true;
		control->enable = false;
		lastButtonPress = control;
		current->setVisible(true);
	}*/
	if (control == btn_profile)
	{
		showTab(control, profile);
		profile->current->setVisible(true);
	}
	if (control == btn_browser)
	{
		showBrowser();
	}
	if (control == btn_create)
	{
		showTab(control, host);
	}
	/*if (control == btn_friends)
	{
		if (current) current->setVisible(false);
		current = friends;
		friends->updateList();
		lastButtonPress->enable = true;
		control->enable = false;
		lastButtonPress = control;
		current->setVisible(true);
	}*/
	if (control == btn_editor)
	{
		showTab(control, editor);
	}
	if (control == btn_option)
	{
		showTab(control, option);
	}
	if (control == btn_quit)
		IDialog::showQuit(scene->font);
	if (btn_resume == control)
	{
		if (scene && scene->client && scene->client->game->thisPlayer && !scene->client->game->isServerGame)
		{
			scene->client->game->thisPlayer->updateSkin();

            Player* tplayer = scene->client->game->thisPlayer;
			net_clsv_svcl_player_update_skin updateSkin;
			updateSkin.playerID = tplayer->playerID;
			memcpy(updateSkin.skin, tplayer->skin.s, (tplayer->skin.len() <= 6)?tplayer->skin.len()+1:7);
			updateSkin.blueDecal[0] = (unsigned char)(tplayer->blueDecal[0] * 255.0f);
			updateSkin.blueDecal[1] = (unsigned char)(tplayer->blueDecal[1] * 255.0f);
			updateSkin.blueDecal[2] = (unsigned char)(tplayer->blueDecal[2] * 255.0f);
			updateSkin.greenDecal[0] = (unsigned char)(tplayer->greenDecal[0] * 255.0f);
			updateSkin.greenDecal[1] = (unsigned char)(tplayer->greenDecal[1] * 255.0f);
			updateSkin.greenDecal[2] = (unsigned char)(tplayer->greenDecal[2] * 255.0f);
			updateSkin.redDecal[0] = (unsigned char)(tplayer->redDecal[0] * 255.0f);
			updateSkin.redDecal[1] = (unsigned char)(tplayer->redDecal[1] * 255.0f);
			updateSkin.redDecal[2] = (unsigned char)(tplayer->redDecal[2] * 255.0f);
			bb_clientSend(scene->client->uniqueClientID, (char*)&updateSkin, sizeof(net_clsv_svcl_player_update_skin), NET_CLSV_SVCL_PLAYER_UPDATE_SKIN);
		}

		menuManager.root->visible = false;
	}
}


#endif

