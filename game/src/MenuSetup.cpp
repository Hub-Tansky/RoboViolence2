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

#ifndef CONSOLE

#include "Scene.h"
#	include "Lang.h"

extern CControl* btn_resume;

// Creating menu
void Scene::createMenu()
{
	//--- Overall control
	menuManager.root = new CControl();
	menuManager.root->font = font;
	menuManager.root->size.set(800,600);
	menuManager.root->backColor.set(.3f,.5f,.8f);
	menuManager.root->foreColor.set(1,1,1);
	menuManager.root->textShadow = true;
	menuManager.root->noFill = true;
	menuManager.root->wide = true;

	//--- Create the main tab container
	mainTab = std::make_unique<CMainTab>(menuManager.root);
	menuLanguage = gameVar.languageFile.s;
}

// A language change: the menus are built from the texts, so build them again and show Options > Video & audio, where
// the picker is (ROBO-021)
void Scene::rebuildMenu()
{
	const bool resume = btn_resume && btn_resume->enable;
	const bool visible = menuManager.root->visible;
	for (CPanel* page : std::initializer_list<CPanel*>{mainTab->profile, mainTab->browser, mainTab->host, mainTab->editor, mainTab->option, mainTab->welcome})
		delete page;
	delete menuManager.root; // and every control under it
	mainTab.reset();
	const int welcomeRuns = gameVar.cl_welcomeRuns; // a new CMainTab counts a Welcome run
	createMenu();
	gameVar.cl_welcomeRuns = welcomeRuns;
	btn_resume->enable = resume;
	menuManager.root->visible = visible;
	mainTab->showTab(mainTab->btn_option, mainTab->option);
	mainTab->option->showSub(COption::SUB_VIDEO);
	if (client) // the in-match menu's own buttons
	{
		client->btn_disconnect->text = lang::tr("lang_disconnect");
		client->btn_mainMenu->text = lang::tr("lang_match_mainMenu");
	}
}

#endif

