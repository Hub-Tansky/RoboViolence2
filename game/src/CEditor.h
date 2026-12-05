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
#ifndef CEDITOR_H_INCLUDED
#define CEDITOR_H_INCLUDED


#include "CPanel.h"
#		include <vector>

class CEditor : public CPanel
{
public:
	CControl * parent;

	// Le son pour quand on clic
	DksSound * m_sfxClic;

	// Le son pour quand on passe au dessus
	DksSound * m_sfxOver;

	// GUI round 7, S09 (ROBO-263): installed maps on the left, the picked one's preview on the right
	CControl* btn_open;
	CControl* btn_new;
	CControl* txt_filter;
	CControl* pnl_list;
	std::vector<CControl*> rows;
	std::vector<CString> mapNames;
	int selected;
	unsigned int preview;
	CVector2i previewSize;
	CVector2f previewCorner;
	CString previewAuthor;

	CEditor(CControl * in_parent, CControl * in_alignTo);
	virtual ~CEditor();

	void select(int index);
	void MouseEnter(CControl * control);
	void Click(CControl * control);
	void DbClick(CControl* control);
	void Paint(CControl* control);
};


#endif
#endif

