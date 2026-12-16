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
#include "SkinTexture.h"
#include "Skins.h"
#include "Lang.h"

#ifndef CONSOLE

#include "CUserLogin.h"
#	include "CMenuManager.h"
#	include "Skins.h"
#	include "UiKit.h"
#	include <algorithm>
#	include "Helper.h"
#	include "GameVar.h"
#	include "Console.h"
#	include "CStatus.h"
#	include "UiGrid.h"

namespace
{
	// The skins the page offers: the art pack's faces, or the BV2 skins without it (ROBO-258, ROBO-278)
	std::vector<std::string> pickable()
	{
		const bool faces = bv2::fullColourSkinsInstalled();
		std::vector<std::string> list = bv2::skins::choices(faces);
		if (faces)
			list.resize(bv2::skins::FACE_COUNT);
		return list;
	}
}

CUserLogin::CUserLogin(CControl * in_parent, CControl * in_alignTo)
{
	m_sfxClic = dksCreateSoundFromFile(bv2::assetPath("sounds/Button"), false);
	m_sfxOver = dksCreateSoundFromFile(bv2::assetPath("sounds/ControlOver"), false);

	qObj = gluNewQuadric();
	tex_baboShadow = dktCreateTextureFromFile(bv2::assetPath("textures/BaboShadow"), DKT_FILTER_BILINEAR);

	parent = in_parent;

	// GUI round 7, S04 (ROBO-263): mock-up lengths are 1080p pixels from the page's top-left (UiKit.h)
	using ui::kit::u;
	const int w = in_parent->size[0];
	instance = new CControl(parent, CVector2i(0, 0), in_parent->size, "", this, "FRAME");
	instance->noFill = true;

	instance->addText(CVector2i(0, u(151)), CVector2i(u(958), u(28)), lang::tr("lang_appearance_chooseYourName"), 22 * ui::kit::R);
	txt_playerName = new CControl(instance, CVector2i(0, u(181)), CVector2i(std::min(u(958), w), u(46)), gameVar.cl_playerName, this, "EDIT");
	txt_playerName->fontSize = 25 * ui::kit::R;
	txt_playerName->SetMaxCarac(24);

	for (int i = 0; i < CARDS; ++i)
	{
		cards[i] = new CControl(instance, CVector2i(i % 4 * u(226 + 17), u(296) + i / 4 * u(128 + 12)), CVector2i(u(226), u(128)), "", this, "BUTTON");
		cards[i]->noFill = true;
	}
	fld_page = new CControl(instance, CVector2i(0, u(729)), CVector2i(u(224), u(42)), "", this, "BUTTON");
	fld_page->noFill = true;
	page = 0;

	// the 3D preview inside the Skin preview plate on the right (Paint)
	const int px = u(990);
	pic_babo = new CControl(instance, CVector2i(px + u(12), u(229)), CVector2i(w - px - u(24), u(382)), "", this, "FRAME");
	pic_babo->noFill = true;

	//--- ROBO-258: the art pack's faces first, then the BV2 skins
	skinChoices = pickable();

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

	//--- For skin purpose
	tex_skin = dktCreateEmptyTexture(64, 32, 3, DKT_FILTER_BILINEAR);
	m_medals = 1430;
	updateSkinInt = 0;

	updateSkin();
}


CUserLogin::~CUserLogin()
{
	gluDeleteQuadric(qObj);
	dktDeleteTexture(&tex_baboShadow);
	dksDeleteSound(m_sfxClic);
	dksDeleteSound(m_sfxOver);
	dktDeleteTexture(&tex_skin);
}



void CUserLogin::updateSkin()
{
	CColor3f redDecalT;
	CColor3f greenDecalT;
	CColor3f blueDecalT;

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
	//--- Ici c'est nowhere on update les couleurs lol
	//--- Si ça changé on update ça au autres joueur!
	redDecalT = gameVar.cl_redDecal;
	greenDecalT = gameVar.cl_greenDecal;
	blueDecalT = gameVar.cl_blueDecal;

	//--- The art pack can finish after the menu is built: list its faces once they load (ROBO-258)
	if (bv2::fullColourSkinsInstalled() != (skinChoices.size() == (size_t)bv2::skins::FACE_COUNT))
	{
		skinChoices = pickable();
	}

	//--- The name may change from the console too
	if (!txt_playerName->haveFocus())
		txt_playerName->text = gameVar.cl_playerName;

	//--- The preview has no team: a full-colour skin's mask shows layer 1, as in a deathmatch (ROBO-258)
	bv2::paintSkinTexture(&tex_skin, gameVar.cl_skin, redDecalT, redDecalT, greenDecalT, blueDecalT);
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
		if (control == cards[i] && page * CARDS + i < (int)skinChoices.size())
			gameVar.cl_skin = skinChoices[page * CARDS + i].c_str();
	if (control == fld_page)
	{
		const int pages = ((int)skinChoices.size() + CARDS - 1) / CARDS;
		page = pages > 0 ? (page + 1) % pages : 0;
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
	// The face on a skin texture (u0, v0, u1, v1), shown on the skin cards. Art pack 16 spreads the face over half the
	// ball.
	const float FACE_U0 = .30f, FACE_V0 = .12f, FACE_U1 = .70f, FACE_V1 = .88f;
}

void CUserLogin::Paint(CControl* control)
{
	namespace k = ui::kit;
	const float R = k::R, x = (float)control->pos[0], y = (float)control->pos[1], w = (float)control->size[0], h = (float)control->size[1];
	const bool hot = menuManager.hoveringControl == control;
	if (control == instance)
	{
		k::pageTitle(lang::tr("lang_menu_appearance"), lang::tr("lang_appearance_chooseTheNameAndSkin"), x, y);
		const float sw = std::min(956 * R, w);
		k::text(lang::tr("lang_appearance_skin"), x, y + 243 * R, 37 * R, k::HEADING);
		k::line(x, y + 286 * R, x + sw);
		const float px = x + 990 * R, pw = x + w - px;
		k::text(lang::tr("lang_appearance_skinPreview"), px, y + 151 * R, 37 * R, k::HEADING);
		k::line(px, y + 194 * R, px + pw);
		k::plate(px, y + 215 * R, pw, 480 * R, k::PANEL);
		k::text(lang::tr(bv2::skins::displayName(gameVar.cl_skin.s).c_str()), px, y + 708 * R, 37 * R, k::HEADING);
		return;
	}
	for (int i = 0; i < CARDS; ++i)
		if (control == cards[i])
		{
			const int index = page * CARDS + i;
			control->visible = index < (int)skinChoices.size();
			if (!control->visible)
				return;
			const std::string& name = skinChoices[index];
			const bool selected = name == gameVar.cl_skin.s;
			k::optionRow(x, y, w, h, selected ? k::ACTIVE : hot ? k::HOVER
																: k::NORMAL);
			if (selected)
				k::flat(x, y, 4 * R, h, k::AMBER);
			const bool faces = bv2::fullColourSkinsInstalled();
			const unsigned int tex = k::texture((faces ? bv2::skins::colourId(name) : bv2::skins::legacyId(bv2::skins::legacyName(name))).c_str());
			k::imagePart(tex, x + (w - 84 * R) / 2, y + 7 * R, 84 * R, 86 * R, FACE_U0, FACE_V0, FACE_U1, FACE_V1);
			k::text(lang::tr(bv2::skins::displayName(name).c_str()), x + w / 2, y + 98 * R, 22 * R, k::BODY_STRONG, selected ? k::AMBER : k::INK, k::CENTRE);
			return;
		}
	if (control == fld_page)
	{
		const int pages = std::max(1, ((int)skinChoices.size() + CARDS - 1) / CARDS);
		k::field(lang::format(lang::tr("lang_appearance_page"), {{"page", std::to_string(page + 1)}, {"pages", std::to_string(pages)}}).c_str(), x, y, w, h, hot ? k::HOVER : k::NORMAL, k::FIELD_CYCLE);
		return;
	}
	if (control == pic_babo)
	{
		//--- We render the babo in 3D
		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
			glMatrixMode(GL_MODELVIEW);
			glPushMatrix();
			//	glPushAttrib(GL_ALL_ATTRIB_BITS);
				glPushAttrib(GL_ENABLE_BIT | GL_POLYGON_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_VIEWPORT_BIT);

					glDepthMask(GL_TRUE);
					const ui::PixelRect r = ui::toPixels((float)control->Rect[0], (float)control->Rect[1], (float)control->Rect[2], (float)control->Rect[3], view::current());
					glViewport((GLint)r.x, (GLint)r.y, (GLsizei)r.w, (GLsizei)(r.h + 1));

					dkglSetProjection(70, 1, 1000, (float)control->size[0], (float)control->size[1]);

					// Truc par default à enabeler
					glEnable(GL_DEPTH_TEST);
					glEnable(GL_CULL_FACE);
					glDisable(GL_TEXTURE_2D);
					glColor3f(1,1,1);

					//--- Camera
					gluLookAt(-4, -12, 7, 0, 0, 5, 0, 0, 1);

					//--- Shadow
					glColor4f(1,1,1,.75f);
					renderTexturedQuad(-8, 8, 16, -16, tex_baboShadow);

					glColor3f(1,1,1);

					//--- La boule
					glDisable(GL_BLEND);
					glEnable(GL_CULL_FACE);
					glEnable(GL_LIGHTING);
					glDepthFunc(GL_LEQUAL);

					dkglSetPointLight(1, -1000, -500, 2000, 1, 1, 1);
					glPushMatrix();
						glTranslatef(0, 0, 5);
						// The skin's poles (gluSphere's z) stay vertical so its faces stand upright while it turns (ROBO-344)
						glRotatef(rollingAngle, 0, 0, 1);


						glEnable(GL_COLOR_MATERIAL);
						glEnable(GL_TEXTURE_2D);
						glBindTexture(GL_TEXTURE_2D, tex_skin);

						glColor3f(1,1,1);
						glPolygonMode(GL_FRONT, GL_FILL);
						gluQuadricTexture(qObj, true);
						gluSphere(qObj, 5, 24, 24);
					glPopMatrix();
					
				glPopAttrib();
			glPopMatrix();
			glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
	}
}

#endif

