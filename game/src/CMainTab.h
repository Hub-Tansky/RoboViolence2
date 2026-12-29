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
#ifndef CMAINTAB_H_INCLUDED
#define CMAINTAB_H_INCLUDED


#include "CListener.h"
#include "CProfile.h"
#include "CBrowser.h"
#include "CControl.h"
#include "CHost.h"
#include "CEditor.h"
#		include "CWelcome.h"
#		include "COption.h"
#		include "CMaster.h"
#		include "dkt_image.h"

#		include <future>
#		include <vector>

class CMainTab : public CListener
{
public:
	CControl * parent;

	// Le son pour quand on clic
	DksSound * m_sfxClic;

	// Le son pour quand on passe au dessus
	DksSound * m_sfxOver;

	//--- The tabs under the title (ROBO-263): Game browser, Appearance, Options, Host game, Map editor, Quit
	CControl* pageAnchor; // pages snap below it
	CControl * btn_profile;
	CControl * btn_browser;
	CControl * btn_create;
	CControl * btn_editor;
	CControl * btn_option;
	CControl * btn_quit;

	//--- Nos menus
	CControl * lastButtonPress;
	CPanel* current;
	CProfile * profile;
	CBrowser * browser;
	CHost * host;
	CEditor * editor;
	COption * option;
	CWelcome* welcome;

	int timeBrowseDelay;

	// Shows tab and presses its button, the one pressed before is released
	void showTab(CControl* button, CPanel* tab);
	// The Game Browser tab; it also asks for the game list
	void showBrowser();
	void recreateHost(); // a fresh Host page, hidden, for maps the editor saved

	// The menu background, the title band and the footer, under the controls (ROBO-263)
	void renderShell();

private:
	// The animated background: a file of JPEG frames, 25 a second, the next one decoded off the main thread (ADR ROBO-466)
	std::vector<long> frameStarts; // offsets into the file
	std::future<bv2::DecodedImage> nextFrame;
	int frame = -1; // on screen, or being decoded
	unsigned int frameTexture = 0;

	void loadBackground();
	void renderBackground(float x, float y, float w, float h);

public:
	CMainTab(CControl * in_parent);
	virtual ~CMainTab();

	void MouseEnter(CControl * control);
	void MouseLeave(CControl * control);
	void MouseDown(CControl * control);
	void MouseUp(CControl * control);
	void MouseMove(CControl * control);
	void Click(CControl * control);

	void update(float delay)
	{
		if (timeBrowseDelay > 0)
		{
			timeBrowseDelay--;
			if (timeBrowseDelay == 0)
			{
				//--- On clear la liste avant
				browser->lst_browseList->clearList();
				browser->nbGames = 0;
				master->requestGames();
			}
		}
		if (current) current->update(delay);
	}
};


#endif
#endif

