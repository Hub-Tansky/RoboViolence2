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
#ifndef CHOST_H_INCLUDED
#define CHOST_H_INCLUDED


#include "CPanel.h"

// A map's walls as a texture (0 if the map can't be read); sets g_size (tiles), g_sizeReal (the used texture part)
// and g_mapAuthor
unsigned int loadMapPreview(CString mapFilename);
extern CVector2i g_size;
extern CVector2f g_sizeReal;
extern char g_mapAuthor[25];

class CHost : public CPanel
{
public:
	CControl * parent;

	// Le son pour quand on clic
	DksSound * m_sfxClic;

	// Le son pour quand on passe au dessus
	DksSound * m_sfxOver;

	// GUI round 7, S08 (ROBO-263)
	CControl * btn_start;
	CControl* btn_advanced;
	bool advanced;

	// Match
	CControl* fld_mode;
	CControl* spn_scoreLimit;
	CControl* spn_winLimit;
	CControl* spn_timeLimit;
	CControl* chk_ff;
	CControl* chk_ffReflect;
	CControl* chk_autoBalance;
	// Shows the fields of the current mode (host-menu-requirements: one limit per mode, team rules in team modes)
	void showModeFields();

	// Map rotation: the thumbnails, and the picked maps in rotation order
	CControl* pnl_rotation;
	std::vector<CControl*> thumbs;
	std::vector<CString> mapNames;
	std::vector<unsigned int> mapTextures;
	std::vector<CVector2i> mapSizes;
	std::vector<CVector2f> mapCorners;
	std::vector<int> rotation;

	// Session
	CControl* pnl_session;
	CControl * txt_gameName;
	CControl* spn_maxPlayer;
	CControl * txt_password;

	// Advanced settings
	CControl* pnl_advanced;
	CControl* fld_ruleset;
	CControl* spn_bots;
	CControl* spn_timeToSpawn;
	CControl* chk_forceRespawn;
	CControl* chk_public;
	CControl* chk_knives;
	CControl* chk_shield;
	CControl* chk_nukeBot;
	CControl* chk_miniBot;
	CControl* spn_port;

	CHost(CControl * in_parent, CControl * in_alignTo);
	virtual ~CHost();

	void MouseEnter(CControl * control);
	void Click(CControl * control);
	void Validate(CControl * control);
	void Paint(CControl* control);
};


#endif
#endif

