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
#include "MessageDialog.h"
#include "CMenuManager.h"
#	include "UiKit.h"

namespace
{
	int lineCount(CString a, CString b, CString c, CString d)
	{
		return 1 + (a != "") + (b != "") + (c != "") + (d != "");
	}
}

MessageDialog::MessageDialog(unsigned int font, DialogButtons buttons, CString caption, CString line1,
							 CString line2, CString line3, CString line4, CString line5)
	: IDialog(font, caption, CVector2i(ui::kit::u(654), lineCount(line2, line3, line4, line5) * ui::kit::u(34)), buttons), lbl_infoLine1(0), lbl_infoLine2(0), lbl_infoLine3(0), lbl_infoLine4(0), lbl_infoLine5(0)
{
	// one body line each, as the round 7 dialog copy (ROBO-263)
	CControl** labels[5] = {&lbl_infoLine1, &lbl_infoLine2, &lbl_infoLine3, &lbl_infoLine4, &lbl_infoLine5};
	CString lines[5] = {line1, line2, line3, line4, line5};
	for (int i = 0; i < 5 && (i == 0 || lines[i] != ""); ++i)
	{
		*labels[i] = new CControl(dialogFrame, CVector2i(0, i * ui::kit::u(34)), CVector2i(dialogFrame->size[0], ui::kit::u(34)), lines[i], this, "LABEL");
		(*labels[i])->fontSize = 26 * ui::kit::R;
	}
}

MessageDialog::~MessageDialog()
{
}

#endif
