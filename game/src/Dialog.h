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
#ifndef DIALOG_H
#define DIALOG_H

#include "CListener.h"
#include "FastDelegate.h"

enum DialogButtons
{
	ButtonsOK,
	ButtonsOKCancel,
	ButtonsYesNo,
	ButtonsYesNoCancel
};

enum DialogState
{
	StateOK,
	StateCancel,
	StateYes,
	StateNo,
	StateNothing
};

class IDialog : public CListener
{
public:
	DialogState state;

	// Sounds
	DksSound * m_sfxClic;
	DksSound * m_sfxOver;

	CString title;

	// Dialog root control
	CControl * dialogRoot;
	// Dialog frames
	CControl * dialogFrameHeader;
	CControl * dialogFrame;
	CControl * dialogFrameButtons;

	fastdelegate::FastDelegate0<> onOkEvent;
	fastdelegate::FastDelegate0<> onCancelEvent;
	fastdelegate::FastDelegate0<> onYesEvent;
	fastdelegate::FastDelegate0<> onNoEvent;

public:
	// Dialog buttons
	CControl * btn_ok;
	CControl * btn_cancel;
	CControl * btn_yes;
	CControl * btn_no;

public:
	// Constructor/Destructor
	IDialog(unsigned int font, CString dialogTitle, CVector2i size, DialogButtons buttons);
	virtual ~IDialog();

	// update
	virtual void update(float delay);

	// render
	virtual void render();

	// Round 7 dialogs (ROBO-263): Quit game? (S15), Quit focused; Server password (S03), Join connects to address
	static void showQuit(unsigned int font);
	static void askPassword(unsigned int font, const CString& server, const CString& address);
	// New map (S09): name, author and size, then the editor opens
	static void askNewMap(unsigned int font);

	// Renames the primary button (OK or Yes) and the other one (Cancel or No), widths follow (ROBO-263)
	void setLabels(const char* primary, const char* secondary = nullptr);

	// CListener Events
	virtual void MouseEnter(CControl * control);
	void Paint(CControl* control) override;
	virtual void Click(CControl * control);

	// Clicks OK (or Cancel) as the mouse does, if the dialog has that button (console editorclick, tests)
	void ClickButton(bool ok)
	{
		CControl* button = ok ? btn_ok : btn_cancel;
		if (button)
			Click(button);
	}

protected:
	// Dialog events
	virtual void OnOk();
	virtual void OnCancel();
	virtual void OnYes();
	virtual void OnNo();

	void Finish();

	void layoutButtons();
};

#endif
#endif //CONSOLE
