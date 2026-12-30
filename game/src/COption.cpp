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
#include "AssetRegistry.h"
#include "FontCodes.h"

#ifndef CONSOLE

#include "COption.h"
#include "GameVar.h"
#include "KeyManager.h"
#	include "Lang.h"
#	include "CMenuManager.h"
#	include "Scene.h"
#	include "MenuKey.h"
#	include <algorithm>
#	include <cmath>

extern Scene * scene;

namespace
{
	// The Screen resolution rows per r_widescreen (0, then 1); 0 0 is the desktop size (ADR 0043)
	struct Resolution { const char * label; int w, h; };
	const int RESOLUTION_ROWS = 6;
	const Resolution RESOLUTIONS_4_3[RESOLUTION_ROWS] = {
		{"lang_options_desktop", 0, 0}, {"640 x 480", 640, 480}, {"800 x 600", 800, 600}, {"1024 x 768", 1024, 768}, {"1280 x 960", 1280, 960}, {"1600 x 1200", 1600, 1200}};
	const Resolution RESOLUTIONS_WIDE[RESOLUTION_ROWS] = {
		{"lang_options_desktop", 0, 0}, {"960 x 600", 960, 600}, {"1280 x 800", 1280, 800}, {"1440 x 900", 1440, 900}, {"1680 x 1050", 1680, 1050}, {"1920 x 1200", 1920, 1200}};

	const Resolution * resolutionsFor(int widescreen)
	{
		return widescreen ? RESOLUTIONS_WIDE : RESOLUTIONS_4_3;
	}

	// The row of the saved r_resolution, or -1 when it is no row
	int resolutionRow()
	{
		const Resolution* rows = resolutionsFor(gameVar.r_widescreen);
		for (int i = 0; i < RESOLUTION_ROWS; ++i)
			if (gameVar.r_resolution == CVector2i(rows[i].w, rows[i].h))
				return i;
		return -1;
	}

	// The Controls bindings, in the round 7 groups (S05)
	struct Binding
	{
		const char* label;
		int GameVar::* key;
	};
	const char* const GROUPS[4] = {"lang_options_movement", "lang_options_combat", "lang_options_chat", "lang_options_matchShortcuts"};
	const int GROUP_ROWS[4] = {4, 5, 2, 4};
	const Binding BINDING_ROWS[COption::BINDINGS] = {
		{"lang_options_moveUp", &GameVar::k_moveUp}, {"lang_options_moveDown", &GameVar::k_moveDown}, {"lang_options_moveLeft", &GameVar::k_moveLeft}, {"lang_options_moveRight", &GameVar::k_moveRight}, {"lang_options_fireWeapon", &GameVar::k_shoot}, {"lang_options_useSecondaryAbility", &GameVar::k_melee}, {"lang_options_throwGrenade", &GameVar::k_throwGrenade}, {"lang_options_throwMolotov", &GameVar::k_throwMolotov}, {"lang_options_pickUpWeapon", &GameVar::k_pickUp}, {"lang_options_chatToEveryone", &GameVar::k_chatAll}, {"lang_options_chatToTeam", &GameVar::k_chatTeam}, {"lang_options_scoreboard", &GameVar::k_showScore}, {"lang_options_matchMenu", &GameVar::k_menuAccess}, {"lang_options_takeScreenshot", &GameVar::k_screenShot}, {"lang_options_exportMatchStats", &GameVar::k_stats}};

	// Quick messages: the first letter is the audience ('a' everyone, 't' team)
	CString* quickMessage(int i)
	{
		CString* messages[COption::QUICK] = {&gameVar.cl_qMsg01, &gameVar.cl_qMsg02, &gameVar.cl_qMsg03, &gameVar.cl_qMsg04,
											 &gameVar.cl_qMsg05, &gameVar.cl_qMsg06, &gameVar.cl_qMsg07, &gameVar.cl_qMsg08, &gameVar.cl_qMsg09, &gameVar.cl_qMsg10};
		return messages[i];
	}
	int* quickKey(int i)
	{
		int* quickKeys[COption::QUICK] = {&gameVar.k_qMsg01, &gameVar.k_qMsg02, &gameVar.k_qMsg03, &gameVar.k_qMsg04,
										  &gameVar.k_qMsg05, &gameVar.k_qMsg06, &gameVar.k_qMsg07, &gameVar.k_qMsg08, &gameVar.k_qMsg09, &gameVar.k_qMsg10};
		return quickKeys[i];
	}

	// Text sizes as cycle steps over r_chatTextSize and r_eventTextSize (8 to 28)
	const int TEXT_SIZES[3] = {18, 23, 28};
	const char* const TEXT_SIZE_NAMES[3] = {"lang_options_small", "lang_options_medium", "lang_options_large"};
	int textSizeStep(int size)
	{
		return size <= 20 ? 0 : size <= 25 ? 1
										   : 2;
	}

	const char* const SUB_NAMES[COption::SUBS] = {"lang_options_controls", "lang_options_videoAudio", "lang_options_headsUpDisplay"};
	const char* const SUB_COPY[COption::SUBS] = {"lang_options_selectABindingThenPress",
												 "lang_options_chooseYourDisplayGraphicsAnd",
												 "lang_options_chooseHowChatMatchEvents"};

	// A round 7 block: a plate with a heading and a rule; returns the content's top
	float block(float x, float y, float w, float h, const char* label)
	{
		namespace k = ui::kit;
		k::plate(x, y, w, h, k::PANEL, &k::STEEL, .93f);
		k::text(label, x + 24 * k::R, y + 17 * k::R, 37 * k::R, k::HEADING);
		k::line(x + 24 * k::R, y + 62 * k::R, x + w - 24 * k::R);
		return y + 78 * k::R;
	}

	void section(float x, float y, float w, const char* label)
	{
		namespace k = ui::kit;
		k::text(label, x, y, 37 * k::R, k::HEADING);
		k::line(x, y + 43 * k::R, x + w);
	}

	// A cycle field's step: the left third steps back
	int cycleStep(const CControl* control)
	{
		return menuManager.mousePos[0] < control->pos[0] + control->size[0] / 3 ? -1 : 1;
	}

	// "pl.po" of a path from lang::languages
	std::string fileName(const std::string& path)
	{
		return path.substr(path.find_last_of('/') + 1);
	}
}



COption::COption(CControl * in_parent, CControl * in_alignTo)
{
	m_sfxClic = dksCreateSoundFromFile(bv2::assetPath("sounds/Button"), false);
	m_sfxOver = dksCreateSoundFromFile(bv2::assetPath("sounds/ControlOver"), false);

	parent = in_parent;

	// GUI round 7, S05 to S07 (ROBO-263): mock-up lengths are 1080p pixels from the page's top-left (UiKit.h)
	using ui::kit::u;
	const float R = ui::kit::R;
	const int w = ui::kit::pageWidth();
	instance = new CControl(parent, CVector2i(0, 0), CVector2i(w, ui::kit::PAGE_H), "", this, "FRAME", in_alignTo, CONTROL_SNAP_BOTTOM);
	instance->noFill = true;
	instance->scrolls = false;

	// ROBO-472: each tab is as wide as its label, so the first label starts at the title's left edge; as high as the
	// main menu's tabs, so the underline of the current one shows
	const int tabHeight = u(51);
	int at = 0;
	for (int i = 0; i < SUBS; ++i)
	{
		const char* label = lang::tr(SUB_NAMES[i]);
		const int width = (int)std::ceil(ui::kit::textWidth(label, (float)tabHeight * .68f, ui::kit::HEADING)); // CControl's tab text size
		tabs[i] = new CControl(instance, CVector2i(at, u(98)), CVector2i(width, tabHeight), label, this, "BUTTON");
		tabs[i]->look = CControl::LOOK_TAB;
		at += width + u(40);
	}
	// the pages after the tabs: children take the mouse in order, and a page covers the whole frame
	for (int i = 0; i < SUBS; ++i)
	{
		subs[i] = new CControl(instance, CVector2i(0, 0), instance->size, "", this, "FRAME");
		subs[i]->noFill = true;
		subs[i]->scrolls = false;
	}

	//--- S05 Controls: four binding groups in two columns, quick chat on the right
	CControl* page = subs[SUB_CONTROLS];
	for (int g = 0, row = 0; g < 4; ++g)
	{
		const int bx = g % 2 * u(412), top = g < 2 ? u(220) : u(526);
		for (int j = 0; j < GROUP_ROWS[g]; ++j, ++row)
		{
			const int y = top + u(54) + j * u(45);
			page->addText(CVector2i(bx + u(7), y + u(6)), CVector2i(u(389 - 117), u(30)), lang::tr(BINDING_ROWS[row].label), 24 * R);
			const int key = gameVar.*BINDING_ROWS[row].key;
			keys[row] = new CControl(page, CVector2i(bx + u(389 - 100), y + u(1)), CVector2i(u(95), u(36)), keyManager.getKeyName(key), this, "KEY");
			keys[row]->selectedIndex = key;
		}
	}
	btn_resetKeys = new CControl(page, CVector2i(0, u(700)), CVector2i(u(270), u(46)), lang::tr("lang_options_resetToDefaults"), this, "BUTTON");
	const int qx = u(835), qw = w - qx;
	for (int i = 0; i < QUICK; ++i)
	{
		const int y = u(303) + i * u(44);
		txt_qMsg[i] = new CControl(page, CVector2i(qx, y), CVector2i(u(330), u(37)), CString("%s", &(quickMessage(i)->s[1])), this, "EDIT");
		txt_qMsg[i]->fontSize = 23 * R;
		key_qMsg[i] = new CControl(page, CVector2i(qx + u(350), y + u(1)), CVector2i(u(96), u(35)), keyManager.getKeyName(*quickKey(i)), this, "KEY");
		key_qMsg[i]->selectedIndex = *quickKey(i);
		fld_qMsgTo[i] = new CControl(page, CVector2i(qx + u(480), y), CVector2i(std::max(qw - u(480), u(150)), u(37)), "", this, "BUTTON");
		fld_qMsgTo[i]->noFill = true;
	}

	//--- S06 Video & audio: Display on the left, Graphics and Audio on the right
	page = subs[SUB_VIDEO];
	const int half = (w - u(24)) / 2, inner = half - u(48);
	const int lx = u(24), rx = half + u(24) + u(24);
	const int top = u(220 + 78);
	fld_displayMode = new CControl(page, CVector2i(lx, top + u(70)), CVector2i(inner, u(46)), "", this, "BUTTON");
	fld_resolution = new CControl(page, CVector2i(lx, top + u(182)), CVector2i(inner, u(46)), "", this, "BUTTON");
	fld_language = new CControl(page, CVector2i(lx, top + u(294)), CVector2i(inner, u(46)), "", this, "BUTTON");
	chk_mapEffects = new CControl(page, CVector2i(rx, top), CVector2i(inner, u(27)), lang::tr("lang_options_showMapSpecificEffectsSuch"), this, "CHECK");
	chk_mapEffects->check = gameVar.r_mapLighting;
	chk_groundMark = new CControl(page, CVector2i(rx, top + u(48)), CVector2i(inner, u(27)), lang::tr("lang_options_showBloodAndExplosionMarks"), this, "CHECK");
	chk_groundMark->check = gameVar.r_showGroundMark;
	chk_halo = new CControl(page, CVector2i(rx, top + u(96)), CVector2i(inner, u(27)), lang::tr("lang_options_haloOnTeammates"), this, "CHECK");
	chk_halo->check = gameVar.cl_teamIndicatorType == 2;
	const int audio = u(501 + 78);
	page->addText(CVector2i(rx, audio + u(6)), CVector2i(u(270), u(30)), lang::tr("lang_options_soundEffectsVolume"), 24 * R);
	slc_volume = new CControl(page, CVector2i(rx + u(275), audio), CVector2i(inner - u(275 + 66), u(42)), "", this, "SLIDER");
	slc_volume->value = (int)(gameVar.s_masterVolume * 100);
	slc_volume->valueMin = 0;
	slc_volume->valueMax = 100;
	chk_music = new CControl(page, CVector2i(rx, audio + u(66)), CVector2i(inner, u(27)), lang::tr("lang_options_playMusicInMenusAnd"), this, "CHECK");
	chk_music->check = gameVar.s_inGameMusic;

	//--- S07 Heads-up display: In-game text and Diagnostics on the left, a live sample on the right
	page = subs[SUB_HUD];
	fld_chatSize = new CControl(page, CVector2i(lx, top + u(30)), CVector2i(inner, u(46)), "", this, "BUTTON");
	chk_eventFeed = new CControl(page, CVector2i(lx, top + u(100)), CVector2i(inner, u(27)), lang::tr("lang_options_showEliminationsAndMatchEvents"), this, "CHECK");
	chk_eventFeed->check = gameVar.r_showEventText;
	fld_eventSize = new CControl(page, CVector2i(lx, top + u(180)), CVector2i(inner, u(46)), "", this, "BUTTON");
	const int diagnostics = u(579 + 78);
	chk_showFps = new CControl(page, CVector2i(lx, diagnostics), CVector2i(inner, u(27)), lang::tr("lang_options_showTheFrameRate"), this, "CHECK");
	chk_showFps->check = gameVar.r_showStats;
	chk_latency = new CControl(page, CVector2i(lx, diagnostics + u(48)), CVector2i(inner, u(27)), lang::tr("lang_options_showYourPingOverTime"), this, "CHECK");
	chk_latency->check = gameVar.r_showLatency;

	for (const auto& entry : lang::languages(gameVar.languageDirs())) // the page is built again on a language change
	{
		languageFiles.push_back("main/languages/" + fileName(entry.first));
		languageNames.push_back(entry.second);
	}
	for (CControl* field : {fld_displayMode, fld_resolution, fld_language, fld_chatSize, fld_eventSize})
		field->noFill = true;

	showSub(SUB_CONTROLS);

	animY = 0;
	velY = 0;
	originalY = instance->localPos[1];
}


COption::~COption()
{
	dksDeleteSound(m_sfxClic);
	dksDeleteSound(m_sfxOver);
}

void COption::showSub(int index)
{
	sub = index;
	for (int i = 0; i < SUBS; ++i)
	{
		tabs[i]->enable = i != sub; // the current tab is the disabled one, as in CMainTab::showTab
		subs[i]->visible = i == sub;
	}
}

void COption::MouseEnter(CControl* control)
{
	if (control->style == "BUTTON" || control->style == "CHECK" || control->style == "KEY")
		dksPlaySound(m_sfxOver, -1, 200);
}

void COption::Click(CControl * control)
{
	if (control->style == "EDIT" || control->style == "BUTTON" || control->style == "CHECK" || control->style == "KEY")
		dksPlaySound(m_sfxClic, -1, 200);

	for (int i = 0; i < SUBS; ++i)
		if (control == tabs[i])
			showSub(i);

	if (control == btn_resetKeys)
	{
		keyManager.resetBindings(gameVar);
		for (int i = 0; i < BINDINGS; ++i)
		{
			keys[i]->selectedIndex = gameVar.*BINDING_ROWS[i].key;
			keys[i]->text = keyManager.getKeyName(keys[i]->selectedIndex);
		}
		for (int i = 0; i < QUICK; ++i)
		{
			key_qMsg[i]->selectedIndex = *quickKey(i);
			key_qMsg[i]->text = keyManager.getKeyName(key_qMsg[i]->selectedIndex);
		}
	}

	for (int i = 0; i < QUICK; ++i)
		if (control == fld_qMsgTo[i])
		{
			CString* message = quickMessage(i);
			message->s[0] = message->s[0] == 'a' ? 't' : 'a';
		}

	// every change applies at once
	if (control == fld_displayMode)
		gameVar.r_fullScreen = !gameVar.r_fullScreen;
	if (control == fld_language)
	{
		// "" (System default), then each language; applies at once (Scene::update rebuilds the menus)
		gameVar.languageFile = CString("%s", lang::nextLanguageFile(gameVar.languageFile.s, languageFiles, cycleStep(control)).c_str());
	}
	if (control == fld_resolution)
	{
		const int row = (resolutionRow() + cycleStep(control) + RESOLUTION_ROWS) % RESOLUTION_ROWS;
		const Resolution& r = resolutionsFor(gameVar.r_widescreen)[row];
		gameVar.r_resolution.set(r.w, r.h);
	}
	if (control == chk_mapEffects)
	{
		gameVar.r_mapLighting = gameVar.r_mapProps = chk_mapEffects->check;
		gameVar.r_weatherEffects = chk_mapEffects->check;
		if (scene && scene->client && scene->client->game && scene->client->game->map)
			scene->client->game->map->reloadWeather(); // weather must reload when it changes
	}
	if (control == chk_groundMark)
		gameVar.r_showGroundMark = chk_groundMark->check;
	if (control == chk_halo)
		gameVar.cl_teamIndicatorType = chk_halo->check ? 2 : 0; // halo on your team, or no halo
	if (control == chk_music)
		gameVar.s_inGameMusic = chk_music->check;
	if (control == fld_chatSize)
		gameVar.r_chatTextSize = TEXT_SIZES[(textSizeStep(gameVar.r_chatTextSize) + cycleStep(control) + 3) % 3];
	if (control == fld_eventSize)
		gameVar.r_eventTextSize = TEXT_SIZES[(textSizeStep(gameVar.r_eventTextSize) + cycleStep(control) + 3) % 3];
	if (control == chk_eventFeed)
		gameVar.r_showEventText = chk_eventFeed->check;
	if (control == chk_showFps)
		gameVar.r_showStats = chk_showFps->check;
	if (control == chk_latency)
		gameVar.r_showLatency = chk_latency->check;
}

void COption::Validate(CControl * control)
{
	if (control->style == "EDIT" || control->style == "KEY")
		dksPlaySound(m_sfxClic, -1, 200);

	for (int i = 0; i < BINDINGS; ++i)
		if (control == keys[i])
		{
			if (BINDING_ROWS[i].key == &GameVar::k_menuAccess)
			{
				// ROBO-304: a click is not a menu key; keep the previous one
				control->selectedIndex = bv2::menuKeyAfterBind(control->selectedIndex, gameVar.k_menuAccess);
				control->text = keyManager.getKeyName(control->selectedIndex);
			}
			gameVar.*BINDING_ROWS[i].key = control->selectedIndex;
		}
	for (int i = 0; i < QUICK; ++i)
	{
		if (control == key_qMsg[i])
			*quickKey(i) = control->selectedIndex;
		if (control == txt_qMsg[i])
			quickMessage(i)->set("%c%s", quickMessage(i)->s[0], txt_qMsg[i]->text.s);
	}
	if (control == slc_volume)
		gameVar.s_masterVolume = (float)slc_volume->value / 100.0f;
}

void COption::Paint(CControl* control)
{
	namespace k = ui::kit;
	const float R = k::R, x = (float)control->pos[0], y = (float)control->pos[1], w = (float)control->size[0], h = (float)control->size[1];
	const k::State state = menuManager.hoveringControl == control ? k::HOVER : k::NORMAL;
	if (control == instance)
	{
		k::pageTitle(lang::tr(SUB_NAMES[sub]), "", x, y);
		k::text(lang::tr(SUB_COPY[sub]), x, y + 160 * R, 27 * R, k::BODY, k::DIM); // under the tabs
		const float half = (w - 24 * R) / 2, rx = x + half + 24 * R, inner = half - 48 * R;
		if (sub == SUB_CONTROLS)
		{
			for (int g = 0, row = 0; g < 4; ++g)
			{
				const float bx = x + (float)(g % 2 * ui::kit::u(412)), top = y + (g < 2 ? 220.f : 526.f) * R, bw = 389 * R;
				section(bx, top, bw, lang::tr(GROUPS[g]));
				for (int j = 0; j < GROUP_ROWS[g]; ++j, ++row)
					k::line(bx, top + (54 + 42) * R + (float)j * 45 * R, bx + bw);
			}
			const float qx = x + 835 * R;
			section(qx, y + 220 * R, x + w - qx, lang::tr("lang_options_quickChat"));
			k::text(lang::tr("lang_options_message"), qx + 3 * R, y + 272 * R, 22 * R, k::BODY_STRONG, k::DIM);
			k::text(lang::tr("lang_options_shortcut"), qx + 350 * R, y + 272 * R, 22 * R, k::BODY_STRONG, k::DIM);
			k::text(lang::tr("lang_options_audience"), qx + 480 * R, y + 272 * R, 22 * R, k::BODY_STRONG, k::DIM);
		}
		else if (sub == SUB_VIDEO)
		{
			const float top = block(x, y + 220 * R, half, 503 * R, lang::tr("lang_options_display"));
			k::text(lang::tr("lang_options_displayChangesApplyWhenYou"), x + 24 * R, top, 22 * R, k::BODY, k::DIM);
			k::text(lang::tr("lang_options_displayMode"), x + 24 * R, top + 40 * R, 22 * R);
			k::text(lang::tr("lang_options_resolution"), x + 24 * R, top + 152 * R, 22 * R);
			k::text(lang::tr("lang_options_language"), x + 24 * R, top + 264 * R, 22 * R);
			block(rx, y + 220 * R, half, 261 * R, lang::tr("lang_options_graphics"));
			block(rx, y + 501 * R, half, 222 * R, lang::tr("lang_options_audio"));
		}
		else
		{
			const float top = block(x, y + 220 * R, half, 339 * R, lang::tr("lang_options_inGameText"));
			k::text(lang::tr("lang_options_chatTextSize"), x + 24 * R, top, 22 * R);
			k::text(lang::tr("lang_options_eventFeedTextSize"), x + 24 * R, top + 150 * R, 22 * R);
			block(x, y + 579 * R, half, 177 * R, lang::tr("lang_options_diagnostics"));
			const float p = block(rx, y + 220 * R, half, 536 * R, lang::tr("lang_options_liveSample")), px = rx + 24 * R;
			k::plate(px, p, inner, 417 * R, k::RAISED);
			const float chat = 27 * R * (float)gameVar.r_chatTextSize / 28, event = 27 * R * (float)gameVar.r_eventTextSize / 28;
			if (gameVar.r_showEventText)
			{
				k::text(lang::tr("lang_options_matchEvents"), px + 20 * R, p + 27 * R, 22 * R, k::BODY, k::INK, k::LEFT, true);
				k::text(lang::tr("lang_options_lordlouTookTheRedFlag"), px + 20 * R, p + 58 * R, event, k::BODY, k::INK, k::LEFT, true);
			}
			k::text(lang::tr("lang_options_teamChat"), px + 20 * R, p + 326 * R, 22 * R, k::BODY, k::INK, k::LEFT, true);
			k::text(lang::tr("lang_options_teamTorqueHoldMid"), px + 20 * R, p + 358 * R, chat, k::BODY, k::INK, k::LEFT, true);
		}
		return;
	}
	if (control == slc_volume)
	{
		k::text(CString("%i%%", slc_volume->value).s, x + w + 66 * R, y + 7 * R, 23 * R, k::BODY, k::INK, k::RIGHT);
		return;
	}
	const char* value = nullptr;
	for (int i = 0; i < QUICK; ++i)
		if (control == fld_qMsgTo[i])
			value = quickMessage(i)->s[0] == 'a' ? lang::tr("lang_options_everyone") : lang::tr("lang_team");
	CString resolution;
	if (control == fld_displayMode)
		value = gameVar.r_fullScreen ? lang::tr("lang_options_fullscreenBorderless") : lang::tr("lang_options_windowed");
	if (control == fld_resolution)
	{
		const int row = resolutionRow();
		resolution = row >= 0 ? CString(lang::tr(resolutionsFor(gameVar.r_widescreen)[row].label)) : CString("%i x %i", gameVar.r_resolution[0], gameVar.r_resolution[1]);
		value = resolution.s;
	}
	std::string language = lang::tr("lang_options_systemLanguage");
	if (control == fld_language)
	{
		for (size_t i = 0; i < languageFiles.size(); ++i)
			if (languageFiles[i] == gameVar.languageFile.s)
				language = languageNames[i];
		value = language.c_str();
	}
	if (control == fld_chatSize)
		value = lang::tr(TEXT_SIZE_NAMES[textSizeStep(gameVar.r_chatTextSize)]);
	if (control == fld_eventSize)
		value = lang::tr(TEXT_SIZE_NAMES[textSizeStep(gameVar.r_eventTextSize)]);
	if (value)
		k::field(value, x, y, w, h, state, k::FIELD_CYCLE);
}

#endif
