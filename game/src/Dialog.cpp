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
#include "Dialog.h"
#include "CMenuManager.h"
#	include "UiGrid.h"
#	include "UiKit.h"

#	include <algorithm>
#	include "Console.h"

namespace
{
	class QuitDialog : public IDialog
	{
	public:
		explicit QuitDialog(unsigned int font) : IDialog(font, "Quit game?", CVector2i(ui::kit::u(614), 0), ButtonsOKCancel)
		{
			setLabels("Quit");
			btn_ok->look = CControl::LOOK_DESTRUCTIVE;
			btn_ok->defaultButton = true;
		}

	protected:
		void OnOk() override { dkwForceQuit(); }
		void OnCancel() override { menuManager.hideDialog(true); }
	};

	class PasswordDialog : public IDialog
	{
		CString address;
		CControl* field;

	public:
		PasswordDialog(unsigned int font, const CString& server, const CString& in_address)
			: IDialog(font, "Server password", CVector2i(ui::kit::u(654), ui::kit::u(130)), ButtonsOKCancel), address(in_address)
		{
			using ui::kit::u;
			setLabels("Join");
			const int w = dialogFrame->size[0];
			dialogFrame->addText(CVector2i(0, 0), CVector2i(w, u(34)), CString("Enter the password to join %s.", server.s), 26 * ui::kit::R);
			dialogFrame->addText(CVector2i(0, u(48)), CVector2i(w, u(28)), "Server password", 22 * ui::kit::R);
			field = new CControl(dialogFrame, CVector2i(0, u(78)), CVector2i(w, u(46)), "", this, "EDIT");
			field->password = true;
			field->fontSize = 25 * ui::kit::R;
			field->set("");
			field->giveFocus();
		}

	protected:
		void OnOk() override
		{
			console->sendCommand(CString("connect %s %s", address.s, field->haveFocus() ? field->s : field->text.s));
			menuManager.hideDialog(true);
		}
		void OnCancel() override { menuManager.hideDialog(true); }
	};
}

void IDialog::showQuit(unsigned int font)
{
	new QuitDialog(font);
}

void IDialog::askPassword(unsigned int font, const CString& server, const CString& address)
{
	new PasswordDialog(font, server, address);
}

IDialog::IDialog(unsigned int font, CString dialogTitle, CVector2i size, DialogButtons buttons)
	:	state(StateNothing)
	,	m_sfxClic(0)
	,	m_sfxOver(0)
	,	dialogRoot(0)
{
	m_sfxClic = dksCreateSoundFromFile(bv2::assetPath("sounds/Button"), false);
	m_sfxOver = dksCreateSoundFromFile(bv2::assetPath("sounds/ControlOver"), false);

	// GUI round 7 dialog (ROBO-263): a raised box over a dimmed screen, title, content, buttons on the right
	using ui::kit::u;
	title = dialogTitle;
	dialogRoot = new CControl();
	dialogRoot->font = font;
	dialogRoot->size.set(800, 600);
	dialogRoot->noFill = true;
	dialogRoot->wide = true;
	dialogRoot->listener = this;

	const int margin = u(38), boxW = std::max(size[0] + 2 * margin, u(730)), boxH = u(99) + size[1] + u(100);
	const CVector2i box((800 - boxW) / 2, (600 - boxH) / 2);
	dialogFrameHeader = new CControl(dialogRoot, box, CVector2i(boxW, u(99)), "", this, "FRAME");
	dialogFrame = new CControl(dialogRoot, CVector2i(box[0] + margin, box[1] + u(99)), size, "", this, "FRAME");
	dialogFrameButtons = new CControl(dialogRoot, CVector2i(box[0], box[1] + u(99) + size[1]), CVector2i(boxW, u(100)), "", this, "FRAME");
	for (CControl* frame : {dialogFrameHeader, dialogFrame, dialogFrameButtons})
		frame->noFill = true;

	const bool ok = buttons == ButtonsOK || buttons == ButtonsOKCancel, cancel = buttons == ButtonsOKCancel || buttons == ButtonsYesNoCancel;
	const bool yesNo = buttons == ButtonsYesNo || buttons == ButtonsYesNoCancel;
	btn_ok = ok ? new CControl(dialogFrameButtons, CVector2i(0, 0), CVector2i(0, 0), "OK", this, "BUTTON") : 0;
	btn_yes = yesNo ? new CControl(dialogFrameButtons, CVector2i(0, 0), CVector2i(0, 0), "Yes", this, "BUTTON") : 0;
	btn_no = yesNo ? new CControl(dialogFrameButtons, CVector2i(0, 0), CVector2i(0, 0), "No", this, "BUTTON") : 0;
	btn_cancel = cancel ? new CControl(dialogFrameButtons, CVector2i(0, 0), CVector2i(0, 0), "Cancel", this, "BUTTON") : 0;
	layoutButtons();
	menuManager.showDialog(this);
}

void IDialog::setLabels(const char* primary, const char* secondary)
{
	if (CControl* first = btn_ok ? btn_ok : btn_yes)
		first->text = primary;
	if (CControl* second = btn_cancel ? btn_cancel : btn_no)
		if (secondary)
			second->text = secondary;
	layoutButtons();
}

void IDialog::layoutButtons()
{
	// right to left: the primary button, then No, then Cancel; each as wide as its label
	using ui::kit::u;
	int right = dialogFrameButtons->size[0] - u(38);
	for (CControl* button : {btn_ok ? btn_ok : btn_yes, btn_no, btn_cancel})
	{
		if (!button)
			continue;
		const int w = std::max(u(120), (int)ui::kit::textWidth(button->text.s, 32 * ui::kit::R, ui::kit::HEADING) + u(56));
		right -= w;
		button->localPos.set(right, u(14));
		button->size.set(w, u(54));
		right -= u(16);
	}
	if (CControl* primary = btn_ok ? btn_ok : btn_yes)
		primary->look = CControl::LOOK_PRIMARY;
}

void IDialog::Paint(CControl* control)
{
	namespace k = ui::kit;
	if (control != dialogRoot)
		return;
	k::flat(0, 0, ui::gridWidth(), ui::GRID_H, k::PANEL, .77f);
	const CControl* top = dialogFrameHeader;
	const float x = (float)top->pos[0], y = (float)top->pos[1];
	k::plate(x, y, (float)top->size[0], (float)(dialogFrameButtons->pos[1] + dialogFrameButtons->size[1] - top->pos[1]), k::RAISED);
	k::text(title.s, x + 38 * k::R, y + 34 * k::R, 45 * k::R, k::HEADING);
}

IDialog::~IDialog()
{
	delete dialogRoot;
}

void IDialog::update(float delay)
{
	// Enter presses the default button, Escape cancels (ROBO-263)
	for (CControl* button : {btn_ok, btn_yes, btn_no, btn_cancel})
		if (button && button->defaultButton && dkiGetState(DIK_RETURN) == DKI_DOWN)
		{
			Click(button);
			return;
		}
	if (btn_cancel && dkiGetState(DIK_ESCAPE) == DKI_DOWN)
	{
		Click(btn_cancel);
		return;
	}
	menuManager.update(delay, dialogRoot);
}

void IDialog::render()
{
	menuManager.render(dialogRoot);
}

void IDialog::MouseEnter(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxOver, -1, 200);
	}
}

void IDialog::Click(CControl * control)
{
	if (control->style == "BUTTON")
	{
		dksPlaySound(m_sfxClic, -1, 200);
	}
	if (btn_ok != 0 && control == btn_ok)
	{
		state = StateOK;
		Finish();
		return;
	}
	if (btn_cancel != 0 && control == btn_cancel)
	{
		state = StateCancel;
		Finish();
		return;
	}
	if (btn_yes != 0 && control == btn_yes)
	{
		state = StateYes;
		Finish();
		return;
	}
	if (btn_no != 0 && control == btn_no)
	{
		state = StateNo;
		Finish();
		return;
	}
}

void IDialog::OnOk()
{
}

void IDialog::OnCancel()
{
}

void IDialog::OnYes()
{
}

void IDialog::OnNo()
{
}

void IDialog::Finish()
{
	if(state == StateOK)
	{
		OnOk();
		if (state == StateOK && !onOkEvent.empty())
			onOkEvent();
	}
	else if(state == StateCancel)
	{
		OnCancel();
		if (state == StateCancel && !onCancelEvent.empty())
			onCancelEvent();
	}
	else if(state == StateYes)
	{
		OnYes();
		if (state == StateYes && !onYesEvent.empty())
			onYesEvent();
	}
	else if(state == StateNo)
	{
		OnNo();
		if (state == StateNo && !onNoEvent.empty())
			onNoEvent();
	}
}

#endif //CONSOLE
