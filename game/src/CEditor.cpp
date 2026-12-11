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

#include "CEditor.h"
#	include "CHost.h"
#	include "CMenuManager.h"
#	include "Dialog.h"
#	include "Scene.h"
#	include "GameVar.h"
#	include "Map.h"
#	include <algorithm>

extern Scene * scene;

CEditor::CEditor(CControl * in_parent, CControl * in_alignTo)
{
	m_sfxClic = dksCreateSoundFromFile(bv2::assetPath("sounds/Button"), false);
	m_sfxOver = dksCreateSoundFromFile(bv2::assetPath("sounds/ControlOver"), false);

	parent = in_parent;

	// mock-up lengths are 1080p pixels from the page's top-left (UiKit.h)
	using ui::kit::u;
	instance = new CControl(parent, CVector2i(0, 0), CVector2i(ui::kit::pageWidth(), ui::kit::PAGE_H), "", this, "FRAME", in_alignTo, CONTROL_SNAP_BOTTOM);
	instance->noFill = true;
	instance->scrolls = false;

	const int lx = u(24), lw = u(532);
	txt_filter = new CControl(instance, CVector2i(lx, u(245)), CVector2i(lw, u(46)), "", this, "EDIT");
	txt_filter->placeholder = lang::tr("lang_editor_filterByName");
	txt_filter->fontSize = 24 * ui::kit::R;
	pnl_list = new CControl(instance, CVector2i(lx, u(245 + 61)), CVector2i(lw, u(407)), "", this, "FRAME");
	pnl_list->noFill = true;

	GetMapList(mapNames);
	std::sort(mapNames.begin(), mapNames.end(), [](const CString& a, const CString& b)
			  { return strcmp(a.s, b.s) < 0; });
	const int rowW = (int)mapNames.size() * u(38) > pnl_list->size[1] ? lw - u(40) : lw;
	for (int i = 0; i < (int)mapNames.size(); ++i)
	{
		rows.push_back(new CControl(pnl_list, CVector2i(0, i * u(38)), CVector2i(rowW, u(38)), "", this, "BUTTON"));
		rows.back()->noFill = true;
	}
	preview = 0;
	selected = -1;
	select(0);

	btn_open = new CControl(parent, CVector2i(0, 0), CVector2i(u(198), u(55)), lang::tr("lang_editor_openMap"), this, "BUTTON");
	btn_open->look = CControl::LOOK_PRIMARY;
	action = btn_open;
	btn_new = new CControl(parent, CVector2i(0, 0), CVector2i(u(159), u(55)), lang::tr("lang_editor_newMap"), this, "BUTTON");
	secondaryAction = btn_new;

	animY = 0;
	velY = 0;
	originalY = instance->localPos[1];
}

CEditor::~CEditor()
{
	dktDeleteTexture(&preview);
	dksDeleteSound(m_sfxClic);
	dksDeleteSound(m_sfxOver);
}

void CEditor::select(int index)
{
	if (index == selected || index >= (int)mapNames.size())
		return;
	selected = index;
	dktDeleteTexture(&preview);
	preview = loadMapPreview(mapNames[index]);
	previewSize = g_size;
	previewCorner = g_sizeReal;
	previewAuthor = g_mapAuthor;
}

void CEditor::MouseEnter(CControl* control)
{
	if (control->style == "BUTTON")
		dksPlaySound(m_sfxOver, -1, 200);
}

void CEditor::Click(CControl * control)
{
	if (control->style == "BUTTON")
		dksPlaySound(m_sfxClic, -1, 200);
	for (int i = 0; i < (int)rows.size(); ++i)
		if (control == rows[i])
			select(i);
	if (control == btn_new)
		IDialog::askNewMap(scene->font);
	if (control == btn_open && selected >= 0)
		scene->edit(mapNames[selected], 32, 32); // an installed map keeps its own size
}

void CEditor::DbClick(CControl* control)
{
	for (int i = 0; i < (int)rows.size(); ++i)
		if (control == rows[i])
			scene->edit(mapNames[i], 32, 32);
}

void CEditor::Paint(CControl* control)
{
	namespace k = ui::kit;
	const float R = k::R, x = (float)control->pos[0], y = (float)control->pos[1], w = (float)control->size[0], h = (float)control->size[1];
	if (control == instance)
	{
		k::pageTitle(lang::tr("lang_menu_mapEditor"), lang::tr("lang_editor_createABlankMapOr"), x, y);
		k::plate(x, y + 167 * R, 580 * R, 570 * R, k::PANEL, &k::STEEL, .93f);
		k::text(lang::tr("lang_editor_installedMaps"), x + 24 * R, y + 184 * R, 37 * R, k::HEADING);
		k::line(x + 24 * R, y + 229 * R, x + 556 * R);

		// the filter hides the rows whose name lacks its text, and closes the gaps
		CString filter("%s", txt_filter->haveFocus() ? txt_filter->s : txt_filter->text.s);
		filter.toLower();
		int shown = 0;
		for (int i = 0; i < (int)rows.size(); ++i)
		{
			CString name("%s", mapNames[i].s);
			name.toLower();
			rows[i]->visible = filter.isNull() || strstr(name.s, filter.s);
			if (rows[i]->visible)
				rows[i]->localPos[1] = shown++ * ui::kit::u(38);
		}

		const float px = x + 605 * R, pw = w - 605 * R, ix = px + 24 * R, iw = pw - 48 * R, iy = y + 245 * R;
		k::plate(px, y + 167 * R, pw, 570 * R, k::PANEL, &k::STEEL, .93f);
		k::text(lang::tr("lang_editor_mapPreview"), ix, y + 184 * R, 37 * R, k::HEADING);
		k::line(ix, y + 229 * R, ix + iw);
		k::plate(ix, iy, iw, 273 * R, k::RAISED);
		if (selected < 0)
			return;
		const float fw = iw - 40 * R, fh = 235 * R, mw = (float)previewSize[0], mh = (float)previewSize[1];
		const float scale = std::min(fw / mw, fh / mh);
		k::imagePart(preview, ix + 20 * R + (fw - mw * scale) / 2, iy + 18 * R + (fh - mh * scale) / 2, mw * scale, mh * scale, 0, 1 - previewCorner[1],
					 previewCorner[0], 1);
		k::text(mapNames[selected].s, ix, iy + 289 * R, 37 * R, k::HEADING);
		k::text(lang::tr("lang_editor_author"), ix, iy + 335 * R, 22 * R, k::BODY, k::DIM);
		k::text(previewAuthor.isNull() ? lang::tr("lang_editor_unknown") : previewAuthor.s, ix + 172 * R, iy + 333 * R, 25 * R);
		k::text(lang::tr("lang_editor_size"), ix, iy + 376 * R, 22 * R, k::BODY, k::DIM);
		k::text(lang::format(lang::tr("lang_editor_sizeTiles"), {{"width", std::to_string(previewSize[0])}, {"height", std::to_string(previewSize[1])}}).c_str(), ix + 172 * R, iy + 374 * R, 25 * R);
		return;
	}
	for (int i = 0; i < (int)rows.size(); ++i)
		if (control == rows[i])
		{
			const bool active = i == selected;
			k::optionRow(x, y, w, h, active ? k::ACTIVE : menuManager.hoveringControl == control ? k::HOVER
																								 : k::NORMAL);
			k::text(mapNames[i].s, x + 14 * R, y + 3 * R, 24 * R, active ? k::BODY_STRONG : k::BODY);
			return;
		}
}


#endif
