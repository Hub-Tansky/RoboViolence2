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
#include "IntroScreen.h"
#	include "FontCodes.h"
#	include "Lang.h"
#	include "UiGrid.h"
#	include "GameVar.h"
#	include "Helper.h"
#	include "Scene.h"
#	include "ViewGeometry.h"

//
// Constructeur
//
IntroScreen::IntroScreen(unsigned int in_font) : font(in_font)
{
	showDelay = 3;
}



//
// Update
//
void IntroScreen::update(float delay)
{
	if (dkiGetFirstDown() != DKI_NOKEY) showDelay = 0;
	showDelay -= delay;
}



//
// Render: "LOADING" fading in and out (PNS-53)
//
void IntroScreen::render()
{
	renderLoading(font, (showDelay > 2) ? 1 - (showDelay - 2) : (showDelay > 1) ? 1 : showDelay);
}



void IntroScreen::renderLoading(unsigned int font, float brightness)
{
	ui::pushOrtho(ui::ANCHOR_CENTRE);
	glPushAttrib((GLbitfield)GL_ENABLE_BIT | (GLbitfield)GL_CURRENT_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	dkfBindFont(font);
	glColor3f(brightness, brightness, brightness);
	CString loading("%s", lang::tr("lang_loading"));
	bv2::upperFontText(loading.s);
	printCenterText(400, 268, 64, loading);
	glPopAttrib();
	ui::popOrtho();
}

view::Rect view::current()
{
	CVector2i res = dkwGetResolution();
	return view::Rect{res[0], res[1]};
}



void IntroScreen::presentLoadingFrame(unsigned int font)
{
	Scene::beginFrame();
	renderLoading(font, 1);
	dkglSwapBuffers();
}
#endif

