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

#include "CBrowser.h"
#	include "Dialog.h"
#	include "GameVar.h"
#	include "Console.h"
#	include "CLobby.h"
#	include "CMaster.h"
#	include "CMenuManager.h"
#	include <algorithm>

// Sorting functor
struct SPingSort
{
	bool operator()(CControl* const & start, CControl* const & end)
	{
		SBrowsableGame* gstart = (SBrowsableGame*)(start->customData);
		SBrowsableGame* gend = (SBrowsableGame*)(end->customData);

		// Items with no customData are not servers and go first
		if ((gstart == 0) && (gend == 0))
			return (start < end);
		else if (gstart == 0)
			return true;
		else if (gend == 0)
			return false;

		// If ping is the same, sort by # of players
		if (gstart->ping == gend->ping)
			return gstart->bv2Row->nbPlayer > gend->bv2Row->nbPlayer;
		else
			return gstart->ping < gend->ping;

	}
};



CBrowser::CBrowser(CControl * in_parent, CControl * in_alignTo)
{
	m_sfxClic = dksCreateSoundFromFile(bv2::assetPath("sounds/Button"), false);
	m_sfxOver = dksCreateSoundFromFile(bv2::assetPath("sounds/ControlOver"), false);

	parent = in_parent;

	// GUI round 7, S02 (ROBO-263): mock-up lengths are 1080p pixels from the page's top-left (UiKit.h)
	using ui::kit::u;
	const int w = ui::kit::pageWidth(), split = w * 53 / 100;
	instance = new CControl(parent, CVector2i(0, 0), CVector2i(w, ui::kit::PAGE_H), "", this, "FRAME", in_alignTo, CONTROL_SNAP_BOTTOM);
	instance->noFill = true;
	instance->scrolls = false;

	btn_refresh = new CControl(instance, CVector2i(w - u(158), u(157)), CVector2i(u(158), u(46)), lang::tr("lang_browser_refresh"), this, "BUTTON");
	btn_refresh->icon = "refresh";

	// the table body under its header row (Paint), four rows tall; its scroll bar sits right of the table
	lst_browseList = new CControl(instance, CVector2i(0, u(268)), CVector2i(w + 20, u(4 * 59)), "", this, "LISTBOX");
	lst_browseList->noFill = true;

	btn_advanced = new CControl(instance, CVector2i(w - u(283), u(512)), CVector2i(u(283), u(53)), lang::tr("lang_host_advancedSettings"), this, "BUTTON");
	btn_advanced->icon = "down";

	//--- Direct connect, shown by the Advanced button (ROBO-463)
	pnl_direct = new CControl(instance, CVector2i(0, u(574)), CVector2i(w, u(118)), "", this, "FRAME");
	pnl_direct->noFill = true;
	pnl_direct->scrolls = false;
	pnl_direct->visible = false;
	pnl_direct->addText(CVector2i(0, 0), CVector2i(w, u(28)), lang::tr("lang_browser_joinPrivateServerByEntering"), 22 * ui::kit::R);
	pnl_direct->addText(CVector2i(0, u(42)), CVector2i(split, u(28)), lang::tr("lang_browser_serverIpAddress"), 22 * ui::kit::R);
	txt_ip = new CControl(pnl_direct, CVector2i(0, u(72)), CVector2i(split, u(46)), (gameVar.cl_lastUsedIP != "0.0.0.0") ? gameVar.cl_lastUsedIP : "", this, "EDIT");
	txt_ip->placeholder = lang::tr("lang_browser_ex203011342");
	pnl_direct->addText(CVector2i(split + u(23), u(42)), CVector2i(w - split - u(23), u(28)), lang::tr("lang_browser_serverPassword"), 22 * ui::kit::R);
	txt_pw = new CControl(pnl_direct, CVector2i(split + u(23), u(72)), CVector2i(w - split - u(23), u(46)), "", this, "EDIT");
	txt_pw->password = true;
	txt_pw->placeholder = lang::tr("lang_browser_optional");
	txt_pw->SetMaxCarac(15); // Client::join keeps 15 bytes
	for (CControl* field : {txt_ip, txt_pw})
		field->fontSize = 25 * ui::kit::R;

	btn_join = new CControl(parent, CVector2i(0, 0), CVector2i(u(198), u(55)), lang::tr("lang_browser_join"), this, "BUTTON");
	btn_join->look = CControl::LOOK_PRIMARY;
	action = btn_join;

	sinceRefresh = 0;
	nbGames = 0;
	rowClicked = false;
	clickInterval = 0;
	lastClicked = 0;
}

//
//--- Update it
//
void CBrowser::updatePerso(float delay)
{
	if (!command.isNull())
	{
		console->sendCommand(command.s);
		command = "";
		menuManager.activeControl = 0;
		menuManager.focusControl = 0;
		menuManager.hoveringControl = 0;
	}
	clickInterval += delay;
	sinceRefresh += delay;
	if (nbGames == 0)
		rowClicked = false; // the list was cleared
	if (lobby)
	{
		SBrowsableGame* bv2Row = 0;
		while ((bv2Row = (SBrowsableGame*)lobby->getNext()))
		{
			SBrowsableGame* holdRow = new SBrowsableGame(*bv2Row); // the next getNext() frees bv2Row
			const int mode = (unsigned char)bv2Row->bv2Row->gameType;
			using ui::kit::u;
			const int w = instance->size[0], h = u(59);
			CControl* gameRow = new CControl(lst_browseList, CVector2i(0, nbGames * h), CVector2i(w, h), "", this, "LABEL");
			gameRow->customData = holdRow; // Voilà pour ça

			CControl* name = gameRow->addText(CVector2i(u(23), 0), CVector2i(u(600), h), bv2Row->bv2Row->serverName, 27 * ui::kit::R, ui::kit::BODY_STRONG);
			const float em = 25 * ui::kit::R;
			gameRow->addText(CVector2i(u(625), 0), CVector2i(w - u(298 + 625), h), mode < gameModeCount() ? lang::tr(gameMode(mode).title) : "", em);
			gameRow->addText(CVector2i(w - u(298), 0), CVector2i(u(150), h), CString("%i / %i", bv2Row->bv2Row->nbPlayer, bv2Row->bv2Row->maxPlayer), em);
			gameRow->addText(CVector2i(w - u(23) - u(150) + 3, 0), CVector2i(u(150), h), bv2Row->ping >= 1000 ? CString("???") : CString("%s", lang::format(lang::tr("lang_browser_pingMs"), {{"ping", std::to_string(bv2Row->ping)}}).c_str()), em)->textAlign = CONTROL_TEXTALIGN_MIDDLERIGHT;

			//--- Build the tooltip
			name->toolTips = CString("%s", lang::format(lang::tr("lang_browser_serverTooltip"), {{"map", bv2Row->bv2Row->map}, {"ip", bv2Row->bv2Row->ip}, {"port", std::to_string(bv2Row->bv2Row->port)}}).c_str());

			nbGames++;
		}

		// Sort	
		std::sort(lst_browseList->children.begin(), lst_browseList->children.end(), SPingSort());

		// Set positions
		for(unsigned int i = 2; i < lst_browseList->children.size(); ++i)
		for(int i = 2; i < (int)lst_browseList->children.size(); ++i)
		{
			lst_browseList->children[i]->localPos.y() = (i - 2) * ui::kit::u(59);
		}

	}
	// Until the player clicks a server, the first one is picked; not while Direct connect shows, where Join takes its address
	if (!rowClicked)
		lst_browseList->selectChild(nbGames > 0 && !pnl_direct->visible ? 0 : -1);
	btn_join->enable = nbGames > 0 || pnl_direct->visible;
}

void CBrowser::Paint(CControl* control)
{
	namespace k = ui::kit;
	const float R = k::R, x = (float)control->pos[0], y = (float)control->pos[1], w = (float)control->size[0];
	if (control == instance)
	{
		k::pageTitle(lang::tr("lang_menu_gameBrowser"), lang::tr("lang_browser_selectAServerAndJoin"), x, y);
		k::text(lang::tr("lang_browser_servers"), x, y + 165 * R, 37 * R, k::HEADING);
		k::flat(x, y + 220 * R, w, 48 * R, k::RAISED);
		const char* heads[4] = {lang::tr("lang_browser_server"), lang::tr("lang_browser_mode"), lang::tr("lang_players"), lang::tr("lang_browser_ping")};
		const float columns[4] = {x + 23 * R, x + 625 * R, x + w - 298 * R, x + w - 23 * R};
		for (int i = 0; i < 4; ++i)
			k::text(heads[i], columns[i], y + 231 * R, 22 * R, k::BODY_STRONG, k::DIM, i == 3 ? k::RIGHT : k::LEFT);
		if (pnl_direct->visible)
			k::text(lang::tr("lang_browser_directConnect"), x, y + 529 * R, 37 * R, k::HEADING);
		if (nbGames == 0)
		{
			// the list is empty: still looking for a while after a refresh, then nothing found
			const bool loading = sinceRefresh < 3;
			const float bw = (w - 22 * R) / 2, by = y + 282 * R; // in the list's first row
			k::plate(x, by, bw, 62 * R, k::PANEL, &k::STEEL, .86f);
			k::text(loading ? lang::tr("lang_browser_loading") : lang::tr("lang_browser_empty"), x + 15 * R, by + 17 * R, 21 * R, k::BODY_STRONG, k::DIM);
			k::text(loading ? lang::tr("lang_browser_lookingForServers") : lang::tr("lang_browser_noServersFound"), x + 121 * R, by + 14 * R, 24 * R);
		}
	}
	else if (control->parent == lst_browseList && control->customData)
	{
		const float h = (float)control->size[1];
		k::optionRow(x, y, w, h, k::NORMAL);
		const SBrowsableGame* game = (SBrowsableGame*)control->customData;
		if (game->bv2Row->password[0])
		{
			const float at = x + 23 * R + k::textWidth(game->bv2Row->serverName, 27 * R, k::BODY_STRONG) + 18 * R;
			k::plate(at, y + 12 * R, 211 * R, 34 * R, k::PANEL);
			k::glyph("lock", at + 8 * R, y + 18 * R, 20 * R);
			k::text(lang::tr("lang_browser_passwordRequired"), at + 38 * R, y + 16 * R, 21 * R);
		}
	}
}

CBrowser::~CBrowser()
{
	dksDeleteSound(m_sfxClic);
	dksDeleteSound(m_sfxOver);
}


void CBrowser::MouseEnter(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxOver, -1, 200);
	}
}
void CBrowser::MouseLeave(CControl * control)
{
}
void CBrowser::MouseDown(CControl * control)
{
}
void CBrowser::MouseUp(CControl * control)
{
}
void CBrowser::MouseMove(CControl * control)
{
}
void CBrowser::Click(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxClic, -1, 200);
	}
	if (control == btn_join)
	{
		if (!pnl_direct->visible)
		{
			// the picked server; clearList() frees the rows but keeps selectedChild, so ask nbGames first
			if (nbGames > 0 && lst_browseList->selectedChild)
			{
				const SBrowsableGame* game = (SBrowsableGame*)lst_browseList->selectedChild->customData;
				if (game->bv2Row->password[0])
					IDialog::askPassword(instance->font, game->bv2Row->serverName, CString("%s %i", game->bv2Row->ip, game->bv2Row->port));
				else
					console->sendCommand(CString("connect %s %i %s", game->bv2Row->ip, game->bv2Row->port, ""));
			}
		}
		else if (!txt_ip->text.isNull())
		{
			gameVar.cl_lastUsedIP = txt_ip->text;

			CString copy = txt_ip->text;
			CString ip  = copy.getFirstToken(' ');
			CString port = copy.getNextToken(' ');

			if (port != "")
				console->sendCommand(CString("connect %s %i %s", ip.s, port.toInt(), txt_pw->text.s));
			else
				console->sendCommand(CString("connect %s %i %s", ip.s, gameVar.cl_port, txt_pw->text.s));
		}
	}
	if (control == btn_advanced)
	{
		pnl_direct->visible = !pnl_direct->visible;
		btn_advanced->icon = pnl_direct->visible ? "up" : "down";
		if (!pnl_direct->visible)
			txt_pw->text = ""; // else a join from the list would send a password the player no longer sees
	}
	if (control == btn_refresh)
	{
		//--- On clear la liste avant
		lst_browseList->clearList();
		nbGames = 0;
		sinceRefresh = 0;
		if (master) master->requestGames();
	}
}
void CBrowser::Validate(CControl * control)
{
	dksPlaySound(m_sfxClic, -1, 200);
}
void CBrowser::DbClick(CControl * control)
{
	if(menuManager.mousePos[1] < 100)
		return;

	// on check si y a un custom data
	if (control->customData)
	{
		rowClicked = true;
		txt_ip->text = ((SBrowsableGame*)(control->customData))->bv2Row->ip;
		txt_ip->text += CString(" " ) + CString("%i", ((SBrowsableGame*)(control->customData))->bv2Row->port);
	}
	// on check si y a un custom data
	if (control->customData)
	{
		//--- Bon, on check pour le double click!
		if (lastClicked == control && clickInterval < 1)
		{
		//	menuManager.activeControl = 0;
		//	menuManager.focusControl = 0;
		//	menuManager.hoveringControl = 0;

		const SBrowsableGame* game = (SBrowsableGame*)control->customData;
		if (game->bv2Row->password[0] && txt_pw->text.isNull())
		{
			// a locked server: ask for its password first (S03)
			IDialog::askPassword(instance->font, game->bv2Row->serverName, CString("%s %i", game->bv2Row->ip, game->bv2Row->port));
			return;
		}
			//--- Bah, on launch ste game là !!!
			command = "connect ";
			command += ((SBrowsableGame*)(control->customData))->bv2Row->ip;
			command += " ";
			command += CString("%i", ((SBrowsableGame*)(control->customData))->bv2Row->port);
			command += " ";
			command += txt_pw->text;
		//	console->sendCommand(command);
		}
		else
		{
			clickInterval = 0;
			lastClicked = control;
		}
	}
}


#endif


