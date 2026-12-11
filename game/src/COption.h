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
#ifndef COPTION_H_INCLUDED
#define COPTION_H_INCLUDED


#include "CPanel.h"

#		include <string>
#		include <vector>

class COption : public CPanel
{
public:
	CControl * parent;

	// Le son pour quand on clic
	DksSound * m_sfxClic;

	// Le son pour quand on passe au dessus
	DksSound * m_sfxOver;

	// GUI round 7 (ROBO-263): S05 Controls, S06 Video & audio, S07 Heads-up display
	enum
	{
		SUB_CONTROLS,
		SUB_VIDEO,
		SUB_HUD,
		SUBS,
		BINDINGS = 15,
		QUICK = 10
	};
	CControl* tabs[SUBS];
	CControl* subs[SUBS];
	int sub;

	// Controls
	CControl* keys[BINDINGS];
	CControl* btn_resetKeys;
	CControl* txt_qMsg[QUICK];
	CControl* key_qMsg[QUICK];
	CControl* fld_qMsgTo[QUICK];

	// Video & audio
	CControl* fld_displayMode;
	CControl* fld_resolution;
	CControl* fld_language; // ROBO-021: System default, then each .po by its own name
	std::vector<std::string> languageFiles, languageNames; // its choices after System default, as saved, and their names
	CControl* chk_mapEffects;
	CControl * chk_groundMark;
	CControl* chk_halo;
	CControl * slc_volume;
	CControl* chk_music;

	// Heads-up display
	CControl* fld_chatSize;
	CControl* chk_eventFeed;
	CControl* fld_eventSize;
	CControl* chk_showFps;
	CControl* chk_latency;

	COption(CControl * in_parent, CControl * in_alignTo);
	virtual ~COption();

	void showSub(int index);
	void MouseEnter(CControl * control);
	void Click(CControl * control);
	void Validate(CControl * control);
	void Paint(CControl* control);
};


#endif
#endif

