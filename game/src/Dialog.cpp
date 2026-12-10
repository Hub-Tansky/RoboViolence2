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
#include "Lang.h"

#ifndef CONSOLE
#include "Dialog.h"
#include "CMenuManager.h"
#	include "UiGrid.h"
#	include "UiKit.h"

#	include <algorithm>
#	include "Console.h"
#	include "GameVar.h"
#	include "Scene.h"

namespace
{
	class QuitDialog : public IDialog
	{
	public:
		explicit QuitDialog(unsigned int font)
			: IDialog(font, lang::tr("lang_dialog_quitGame"), CVector2i(ui::kit::u(614), 0), ButtonsOKCancel)
		{
			setLabels(lang::tr("lang_quit"));
			btn_ok->look = CControl::LOOK_PRIMARY;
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
			: IDialog(font, lang::tr("lang_browser_serverPassword"), CVector2i(ui::kit::u(654), ui::kit::u(130)), ButtonsOKCancel), address(in_address)
		{
			using ui::kit::u;
			setLabels(lang::tr("lang_browser_join"));
			const int w = dialogFrame->size[0];
			dialogFrame->addText(CVector2i(0, 0), CVector2i(w, u(34)), CString("%s", lang::format(lang::tr("lang_dialog_enterPassword"), {{"server", server.s}}).c_str()), 26 * ui::kit::R);
			dialogFrame->addText(CVector2i(0, u(48)), CVector2i(w, u(28)), lang::tr("lang_browser_serverPassword"), 22 * ui::kit::R);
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

extern Scene* scene;

namespace
{
	class NewMapDialog : public IDialog
	{
		CControl* name;
		CControl* author;
		CControl* width;
		CControl* height;

		CControl* spin(int x, int y, int w)
		{
			CControl* control = new CControl(dialogFrame, CVector2i(x, y), CVector2i(w, ui::kit::u(46)), "32", this, "SPIN");
			control->value = 32;
			control->valueMin = 16;
			control->valueMax = 64;
			control->fontSize = 24 * ui::kit::R;
			return control;
		}

	public:
		explicit NewMapDialog(unsigned int font)
			: IDialog(font, lang::tr("lang_editor_newMap"), CVector2i(ui::kit::u(654), ui::kit::u(254)), ButtonsOKCancel)
		{
			using ui::kit::u;
			const float R = ui::kit::R;
			setLabels(lang::tr("lang_dialog_createMap"));
			const int w = dialogFrame->size[0], col = (w - u(20)) / 2;
			dialogFrame->addText(CVector2i(0, 0), CVector2i(col, u(28)), lang::tr("lang_dialog_mapName"), 22 * R);
			dialogFrame->addText(CVector2i(col + u(20), 0), CVector2i(col, u(28)), lang::tr("lang_editor_author"), 22 * R);
			name = new CControl(dialogFrame, CVector2i(0, u(30)), CVector2i(col, u(46)), "", this, "EDIT");
			name->SetMaxCarac(15);
			author = new CControl(dialogFrame, CVector2i(col + u(20), u(30)), CVector2i(col, u(46)), gameVar.cl_mapAuthorName, this, "EDIT");
			author->SetMaxCarac(24);
			dialogFrame->addText(CVector2i(0, u(100)), CVector2i(w, u(34)), lang::tr("lang_dialog_enter1664TilesFor"), 25 * R);
			dialogFrame->addText(CVector2i(0, u(146)), CVector2i(col, u(28)), lang::tr("lang_dialog_width"), 22 * R);
			dialogFrame->addText(CVector2i(col + u(20), u(146)), CVector2i(col, u(28)), lang::tr("lang_dialog_height"), 22 * R);
			width = spin(0, u(176), col);
			height = spin(col + u(20), u(176), col);
			for (CControl* field : {name, author})
				field->fontSize = 24 * R;
			name->set("");
			name->giveFocus();
		}

	protected:
		void OnOk() override
		{
			CString map("%s", name->haveFocus() ? name->s : name->text.s);
			map.resize(15);
			map.trim(' ');
			if (map.isNull())
				return;
			gameVar.cl_mapAuthorName.set("%.24s", author->haveFocus() ? author->s : author->text.s);
			const int w = width->value, h = height->value;
			menuManager.hideDialog(true); // deletes this dialog
			scene->edit(map, w, h); // not the console's edit command: it splits names at spaces
		}
		void OnCancel() override { menuManager.hideDialog(true); }
	};
}

void IDialog::askNewMap(unsigned int font)
{
	new NewMapDialog(font);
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
	btn_yes = yesNo ? new CControl(dialogFrameButtons, CVector2i(0, 0), CVector2i(0, 0), lang::tr("lang_yesQ"), this, "BUTTON") : 0;
	btn_no = yesNo ? new CControl(dialogFrameButtons, CVector2i(0, 0), CVector2i(0, 0), lang::tr("lang_noQ"), this, "BUTTON") : 0;
	btn_cancel = cancel ? new CControl(dialogFrameButtons, CVector2i(0, 0), CVector2i(0, 0), lang::tr("lang_cancel"), this, "BUTTON") : 0;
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
