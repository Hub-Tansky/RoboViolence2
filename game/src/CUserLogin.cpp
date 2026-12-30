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
#include "ShellModel.h"
#include "Lang.h"

#ifndef CONSOLE

#include "CUserLogin.h"
#	include "CMenuManager.h"
#	include "UiKit.h"
#	include <algorithm>
#	include "Helper.h"
#	include "GameVar.h"
#	include "Console.h"
#	include "CStatus.h"
#	include "UiGrid.h"
#	include "dko.h"

CUserLogin::CUserLogin(CControl * in_parent, CControl * in_alignTo)
{
	m_sfxClic = dksCreateSoundFromFile(bv2::assetPath("sounds/Button"), false);
	m_sfxOver = dksCreateSoundFromFile(bv2::assetPath("sounds/ControlOver"), false);

	parent = in_parent;

	// GUI round 7, S04 (ROBO-263): mock-up lengths are 1080p pixels from the page's top-left (UiKit.h)
	using ui::kit::u;
	const int w = in_parent->size[0];
	instance = new CControl(parent, CVector2i(0, 0), in_parent->size, "", this, "FRAME");
	instance->noFill = true;

	// the name field looks as the Host page's game name
	txt_playerName = new CControl(instance, CVector2i(0, u(181)), CVector2i(u(358), u(46)), gameVar.cl_playerName, this, "EDIT");
	txt_playerName->fontSize = 24 * ui::kit::R;
	txt_playerName->SetMaxCarac(24);

	for (int i = 0; i < CARDS; ++i)
	{
		const int left = i % COLUMNS * (w + u(17)) / COLUMNS, right = (i % COLUMNS + 1) * (w + u(17)) / COLUMNS - u(17);
		cards[i] = new CControl(instance, CVector2i(left, u(296) + i / COLUMNS * u(128 + 12)), CVector2i(right - left, u(128)), "", this, "BUTTON");
		cards[i]->noFill = true;
	}
	fld_page = new CControl(instance, CVector2i(0, u(729)), CVector2i(u(224), u(42)), "", this, "BUTTON");
	fld_page->noFill = true;
	page = 0;

	lbl_killWeapon[8] = 0;
	lbl_killWeapon[9] = 0;
	lbl_killWeapon[10] = 0;
	lbl_killWeapon[11] = 0;
	lbl_killWeapon[12] = 0;
	lbl_killWeapon[13] = 0;
	lbl_killWeapon[14] = 0;
	lbl_killWeapon[15] = 0;
	lbl_killWeapon[16] = 0;
	lbl_killWeapon[17] = 0;
	lbl_killWeapon[18] = 0;
	lbl_killWeapon[19] = 0;

	animY = 0;
	velY = 0;
	originalY = instance->localPos[1];

	rollingAngle = 0;

	turningShell = -1;
	m_medals = 1430;
	updateSkinInt = 0;

	updateSkin();
}


CUserLogin::~CUserLogin()
{
	dksDeleteSound(m_sfxClic);
	dksDeleteSound(m_sfxOver);
}

void CUserLogin::updateSkin()
{
	/*	for (i=0;i<11;++i)
	{
		if (!(1 << i & m_medals))
		{
			pic_medals[i]->enable = false;
		}
		pic_medals[i]->visible = true;
	}*/

	//--- Les stats
	/*	lbl_honor->text = CString("") + (int)gameVar.scl_honor;
	lbl_xp->text = CString("") + (int)gameVar.scl_xp;
	lbl_leftToNextLevel->text = CString("") + (int)gameVar.scl_leftToNextLevel;
	lbl_totalKill->text = CString("") + (int)gameVar.scl_totalKill;
	lbl_totalDeath->text = CString("") + (int)gameVar.scl_totalDeath;
	lbl_ratio->text = CString("%.02f", (float)gameVar.scl_totalKill / (float)gameVar.scl_totalDeath);
	lbl_weaponOfChoice->text = "None";
	for (i=0;i<20;++i)
	{
		if (lbl_killWeapon[i]) lbl_killWeapon[i]->text = CString("") + (int)gameVar.scl_killWeapon[i];
	}
	if (gameVar.weapons[gameVar.scl_weaponOfChoice]) lbl_weaponOfChoice->text = gameVar.weapons[gameVar.scl_weaponOfChoice]->weaponName;
*/
	//--- The name may change from the console too
	if (!txt_playerName->haveFocus())
		txt_playerName->text = gameVar.cl_playerName;
}

void CUserLogin::MouseEnter(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxOver, -1, 200);
	}
}
void CUserLogin::MouseLeave(CControl * control)
{
}
void CUserLogin::MouseDown(CControl * control)
{
}
void CUserLogin::MouseUp(CControl * control)
{
}
void CUserLogin::MouseMove(CControl * control)
{
}
void CUserLogin::Click(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxClic, -1, 200);
	}
	for (int i = 0; i < CARDS; ++i)
	{
		const int index = page * CARDS + i;
		if (control == cards[i] && index >= 0 && index < bv2::skins::SHELL_COUNT)
		{
			turningShell = index;
			rollingAngle = 0;
			gameVar.cl_skin = bv2::skins::SHELLS[index].skin;
		}
	}
	if (control == fld_page)
	{
		const int pages = (bv2::skins::SHELL_COUNT + CARDS - 1) / CARDS;
		page = pages > 0 ? (page + 1) % pages : 0;
		for (int i = 0; i < CARDS; ++i)
			cards[i]->visible = page * CARDS + i < bv2::skins::SHELL_COUNT; // the last page may be short
	}
	if (control == btn_login)
	{
		// Username can be no longer than 20 characters
		CString username = txt_userName->text;
		username.resize(20);

		// Check if settings changed
		if(gameVar.cl_accountUsername != username || gameVar.cl_accountPassword != txt_password->text)
		{
			//status->set(CStatus::OFFLINE);
			// Save Settings
			gameVar.cl_accountUsername = username;
			gameVar.cl_accountPassword = txt_password->text;
			status->set(CStatus::ONLINE);
		}
	}
	if (control == btn_createAccount)
	{
	// The original registration website is gone; there is nothing to open until an account service is configured.
	console->add("\x4> Account registration is not available");
		dkwForceQuit();
	}
}
void CUserLogin::Validate(CControl * control)
{
	if(control->style == "EDIT")
	{
		dksPlaySound(m_sfxClic, -1, 200);
		if (control == txt_playerName)
		{
			// A blank name is not taken; the field shows the current one again
			if (txt_playerName->text.isNull())
				txt_playerName->text = gameVar.cl_playerName;
			else
				gameVar.cl_playerName = txt_playerName->text;
		}
	}
}
namespace
{
	// Shell in 3D in a square of grid units, turned angle degrees around its upright axis; no team, so its free finish
	void preview(const bv2::skins::Shell& shell, float x, float y, float size, float angle)
	{
		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
		glPushAttrib(GL_ENABLE_BIT | GL_POLYGON_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_VIEWPORT_BIT);
		const ui::PixelRect r = ui::toPixels(x, y, size, size, view::current());
		glViewport((GLint)r.x, (GLint)r.y, (GLsizei)r.w, (GLsizei)r.h);
		dkglSetProjection(48, 1, 1000, size, size);
		dkglLookAt(-4, -12, 2, 0, 0, 0, 0, 0, 1);

		glDepthMask(GL_TRUE);
		glDepthFunc(GL_LEQUAL);
		glEnable(GL_DEPTH_TEST);
		glEnable(GL_CULL_FACE);
		glEnable(GL_LIGHTING);
		glEnable(GL_COLOR_MATERIAL);
		glDisable(GL_BLEND);
		glColor3f(1, 1, 1);
		dkglSetPointLight(1, -1000, -500, 2000, 1, 1, 1);
		glRotatef(angle, 0, 0, 1);
		dkoPushRenderState();
		dkoDisable(DKO_MULTIPASS); // as in a match (Game::render)
		bv2::drawShell(shell, bv2::skins::FREE, 5);
		dkoPopRenderState();

		glPopAttrib();
		glPopMatrix();
		glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
	}
}

void CUserLogin::Paint(CControl* control)
{
	namespace k = ui::kit;
	const float R = k::R, x = (float)control->pos[0], y = (float)control->pos[1], w = (float)control->size[0], h = (float)control->size[1];
	const bool hot = menuManager.hoveringControl == control;
	if (control == instance)
	{
		k::pageTitle(lang::tr("lang_menu_appearance"), lang::tr("lang_appearance_chooseTheNameAndSkin"), x, y);
		k::text(lang::tr("lang_appearance_chooseYourName"), x, y + 151 * R, 22 * R);
		k::text(lang::tr("lang_appearance_skin"), x, y + 243 * R, 37 * R, k::HEADING);
		k::line(x, y + 286 * R, x + w);
		return;
	}
	for (int i = 0; i < CARDS; ++i)
		if (control == cards[i])
		{
			const int index = page * CARDS + i;
			if (index >= bv2::skins::SHELL_COUNT)
				return;
			const bv2::skins::Shell& shell = bv2::skins::SHELLS[index];
			const bool selected = std::string(shell.skin) == gameVar.cl_skin.s;
			k::optionRow(x, y, w, h, selected ? k::ACTIVE : hot ? k::HOVER
																: k::NORMAL);
			if (selected)
				k::flat(x, y, 4 * R, h, k::AMBER);
			preview(shell, x + (w - 90 * R) / 2, y + 4 * R, 90 * R, index == turningShell ? rollingAngle : 0);
			k::text(lang::tr(shell.nameKey), x + w / 2, y + 98 * R, 22 * R, k::BODY_STRONG, selected ? k::AMBER : k::INK, k::CENTRE);
			return;
		}
	if (control == fld_page)
	{
		const int pages = std::max(1, (bv2::skins::SHELL_COUNT + CARDS - 1) / CARDS);
		k::field(lang::format(lang::tr("lang_appearance_page"), {{"page", std::to_string(page + 1)}, {"pages", std::to_string(pages)}}).c_str(), x, y, w, h, hot ? k::HOVER : k::NORMAL, k::FIELD_CYCLE);
		return;
	}
}

#endif

