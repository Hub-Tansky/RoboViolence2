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
#include "FontCodes.h"

#ifndef CONSOLE


#include "CListener.h"
#include "CControl.h"
#include "Helper.h"
#include "CMenuManager.h"
#include "KeyManager.h"
#include "GameVar.h"
#	include "UiGrid.h"
#	include "UiKit.h"

CControl::CControl()
{
	isCheckBox = false;
	customData = 0;
	backColor.set(.7f,.7f,.7f);
	foreColor.set(0,0,0);
	borderColor.set(0,0,0);
	font = 0; //--- Should be set
	frame3D = false;
	buttonPush = false;
	listener = 0;
	parent = 0;
	textAlign = CONTROL_TEXTALIGN_MIDDLECENTER;
	textSize = 25;
	mouseOver = false;
	isHoverable = false;
	textShadow = false;
	anim = 0;
	style = "NONE";
	editable = false;
	isFocusable = false;
	frame2D = false;
	password = false;
	noFill = false;
	texture = 0;
	textureCorner = CVector2f(1.0f, 1.0f);
	useTextureCorner = false;
	perfectFitTexture = false;
	partOfScroll = false;
	vscroll = 0;
	hscroll = 0;
	vscrollB1 = 0;
	vscrollB2 = 0;
	hscrollB1 = 0;
	hscrollB2 = 0;
	vscrollBar = 0;
	hscrollBar = 0;
	hoverFreq = .5f;
	selectableChildren = false;
	selectedChild = 0;
	hoveringChild = 0;
	value = 0;
	valueMin = 0;
	valueMax = 10;
	spinU = 0;
	spinD = 0;
	check = false;
	anchor = ui::ANCHOR_CENTRE;
	look = LOOK_SECONDARY;
	superPanel = false;
	slider = false;
	noFrame = false;
	selectedIndex = 0;
	visible = true;
	enable = true;
}

CControl::CControl(CControl * in_parent, 
				   CVector2i in_pos, 
				   CVector2i in_size, 
				   CString in_text, 
				   CListener * in_listener, 
				   CString in_style, 
				   CControl * snapTo, 
				   int snapFlag,
				   int spacer, 
				   bool in_partOfScroll)
{
	anim = 0;
	isCheckBox = false;
	customData = 0;
	parent = in_parent;
	backColor.set(.7f,.7f,.7f);
	foreColor.set(0,0,0);
	borderColor.set(0,0,0);
	font = 0; //--- Should be set
	frame3D = false;
	buttonPush = false;
	listener = 0;
	textAlign = CONTROL_TEXTALIGN_MIDDLECENTER;
	textSize = 25;
	mouseOver = false;
	isHoverable = false;
	textShadow = false;
	style = in_style;
	editable = false;
	isFocusable = false;
	frame2D = false;
	password = false;
	noFill = false;
	noFrame = false;
	texture = 0;
	textureCorner = CVector2f(1.0f, 1.0f);
	useTextureCorner = false;
	perfectFitTexture = false;
	partOfScroll = in_partOfScroll;
	vscroll = 0;
	hscroll = 0;
	vscrollB1 = 0;
	vscrollB2 = 0;
	hscrollB1 = 0;
	hscrollB2 = 0;
	vscrollBar = 0;
	hscrollBar = 0;
	hoverFreq = .5f;
	selectableChildren = false;
	selectedChild = 0;
	hoveringChild = 0;
	value = 0;
	valueMin = 0;
	valueMax = 10;
	spinU = 0;
	spinD = 0;
	superPanel = false;
	check = false;
	anchor = ui::ANCHOR_CENTRE;
	look = LOOK_SECONDARY;
	slider = false;
	selectedIndex = 0;
	visible = true;
	enable = true;

	localPos = in_pos;
	size = in_size;
	text = in_text;

	if (parent)
	{
		//pos = localPos + parent->pos;
		backColor = parent->backColor;
		foreColor = parent->foreColor;
		borderColor = parent->borderColor;
		font = parent->font;
		listener = parent->listener;
		textAlign = parent->textAlign;
		parent->addChild(this);
		textShadow = parent->textShadow;
	}

	imgColor = backColor;

	if (in_listener) listener = in_listener;

	if (in_style == "SUPER_PANEL")
	{
		superPanel = true;
	}
	if (in_style == "BUTTON")
	{
		buttonPush = true;
		frame3D = true;
		isHoverable = true;
	}
	if (in_style == "EDIT")
	{
		editable = true;
		buttonPush = false;
		frame3D = false;
		frame2D = true;
		isHoverable = true;
		isFocusable = true;
		backColor.set(0,0,0);
		borderColor.set(1,1,1);
		textAlign = CONTROL_TEXTALIGN_MIDDLELEFT;
	}
	if (in_style == "KEY")
	{
		buttonPush = true;
		frame3D = true;
		isHoverable = true;
		editable = false;
		isHoverable = true;
		isFocusable = true;
	}
	if (in_style == "FRAME")
	{
		frame3D = true;
	}
	if (in_style == "LABEL")
	{
		textAlign = CONTROL_TEXTALIGN_MIDDLELEFT;
		noFill = true;
	}
	if (in_style == "LISTBOX")
	{
		selectableChildren = true;
		selectedChild = 0;
		frame2D = true;
		buttonPush = false;
		frame3D = false;
	}
	if (in_style == "SPIN")
	{
		editable = true;
		buttonPush = false;
		frame3D = false;
		frame2D = true;
		isHoverable = true;
		isFocusable = true;
		textAlign = CONTROL_TEXTALIGN_MIDDLELEFT;
	//	backColor.set(.25f,0,.5f);
	//	borderColor.set(1,1,1);
	}
	if (in_style == "CHECK")
	{
		isCheckBox = true;
		buttonPush = true;
		frame3D = true;
		isHoverable = true;
	//	backColor.set(0,0,0);
	//	borderColor.set(1,1,1);
	}
	if (in_style == "SLIDER")
	{
		slider = true;
	}

	if (snapTo)
	{
		switch (snapFlag)
		{
		case CONTROL_SNAP_TOP:
			localPos = snapTo->localPos;
			localPos[1] -= size[1] - spacer;
			break;
		case CONTROL_SNAP_RIGHT:
			localPos = snapTo->localPos;
			localPos[0] += snapTo->size[0] + spacer;
			break;
		case CONTROL_SNAP_BOTTOM:
			localPos = snapTo->localPos;
			localPos[1] += snapTo->size[1] + spacer;
			break;
		case CONTROL_SNAP_LEFT:
			localPos = snapTo->localPos;
			localPos[0] -= size[0] - spacer;
			break;
		}
	}

	if (in_style == "SEPARATOR")
	{
		if (parent)
		{
			localPos.set(20, localPos[1]);
			size.set(parent->size[0] - 40, 20);
			frame3D = false;
			frame2D = true;
		}
	}

	if (in_style == "SEPARATOR_THIN")
	{
		if (parent)
		{
			backColor * 0.3f;
			localPos.set(20, localPos[1]);
			size.set(parent->size[0] - 40, 5);
			frame3D = false;
			frame2D = true;
		}
	}

	lastPos = localPos;
	lastSize = size;

	//--- Now lets create his scroll bars
	if (!partOfScroll)
	{
		vscroll = new CControl(this, CVector2i(size[0] - 20, 0), CVector2i(20, size[1]), "", this, "", 0, 1, 5, true); // full height: no list here scrolls sideways
		vscroll->backColor.set(.06f, .07f, .08f); // the track, dark under the raised thumb (ROBO-263)
		hscroll = new CControl(this, CVector2i(0, size[1] - 20), CVector2i(size[0]-20,20),"",this,"",0,1,5,true);
		hscroll->backColor.set(.06f, .07f, .08f);

		vscrollB1 = new CControl(vscroll, CVector2i(0,0), CVector2i(20,20),"",this,"BUTTON",0,1,5,true);
		vscrollB1->backColor = backColor * 1.4f;
		vscrollB2 = new CControl(vscroll, CVector2i(0,vscroll->size[1]-20), CVector2i(20,20),"",this,"BUTTON",0,1,5,true);
		vscrollB2->backColor = backColor * 1.4f;

		hscrollB1 = new CControl(hscroll, CVector2i(0,0), CVector2i(20,20),"",this,"BUTTON",0,1,5,true);
		hscrollB1->backColor = backColor * 1.4f;
		hscrollB2 = new CControl(hscroll, CVector2i(hscroll->size[0]-20,0), CVector2i(20,20),"",this,"BUTTON",0,1,5,true);
		hscrollB2->backColor = backColor * 1.4f;

		vscrollBar = new CControl(vscroll, CVector2i(0,20), CVector2i(20,vscroll->size[1]-40),"",this,"BUTTON",0,1,5,true);
		vscrollBar->backColor = backColor * 1.4f;
		hscrollBar = new CControl(hscroll, CVector2i(20,0), CVector2i(hscroll->size[0]-40,20),"",this,"BUTTON",0,1,5,true);
		hscrollBar->backColor = backColor * 1.4f;

		vscroll->visible = false;
		hscroll->visible = false;

		vscrollB1->icon = "up";

		vscrollB2->icon = "down";

		hscrollB1->icon = "left";

		hscrollB2->icon = "right";
	}

	//--- Create now his spin buttons
	if (style == "SPIN")
	{
		// the field draws the round 7 steppers (UiKit.h field); the buttons over them only take the clicks
		const int sw = ui::kit::u(35);
		spinU = new CControl(this, CVector2i(size[0] - sw, 0), CVector2i(sw, size[1] / 2), "", this, "BUTTON", 0, 1, 5, false);
		spinU->noFill = true;
		spinU->visible = true;

		spinD = new CControl(this, CVector2i(size[0] - sw, size[1] / 2), CVector2i(sw, size[1] / 2), "", this, "BUTTON", 0, 1, 5, false);
		spinD->noFill = true;
		spinD->visible = true;
	}

//	render();
}


CControl::~CControl()
{
	m_radios.clear();
	if (customData) ::operator delete(customData); // untyped payload: release the memory only (was `delete void*`)
	loseFocus();
	int i=0;

	//--- Delete himself in the parent
	if (parent)
	{
		for (i=0; i<(int)parent->children.size(); ++i)
		{
			if (parent->children[i] == this)
			{
				parent->children.erase(parent->children.begin() + i);
				break;
			}
		}
	}

	while (children.size() > 0)
	{
		delete children[0];
	}

	if (menuManager.hoveringControl == this) menuManager.hoveringControl = 0;
	if (menuManager.activeControl == this) menuManager.activeControl = 0;
	if (menuManager.focusControl == this) menuManager.focusControl = 0;
}



//
//--- Update
//
void CControl::update(float delay)
{
	if (superPanel)
	{
		anim += delay * 30;
		while (anim >= 360) anim -= 360;
	}

  int i;
	if (parent)
	{
	//	pos = parent->pos + localPos - parent->scrollPos;
	//	localPos = pos - parent->pos;
	//	if (partOfScroll) pos = parent->pos + localPos;
	pos = localPos + parent->pos;
	if (!parent->wide) // the menu root never scrolls, though its pages reach past its 800 (ROBO-263)
		pos -= parent->scrollPos;
	if (partOfScroll)
		pos = localPos + parent->pos;
	}
	else
	{
		pos = localPos;
		pos[0] += (int)ui::shift((ui::Anchor)anchor); // a top-level control sits at its anchor (ROBO-305)
	}

	if (!visible) return;

	//--- Childs dabords!
	for (i=0;i<(int)children.size();++i)
	{
	//	if (!children[i]->enable) continue;
		if (!children[i]->visible) continue;
		children[i]->update(delay);
	}

//	if (!enable) return;

	//--- Nous apres
	localMousePos = menuManager.mousePos - pos;

	//--- We clamp with the parent!!! Important while scrolling
	if (!menuManager.activeControl || menuManager.activeControl == this)
	{
		bool canBeOver = true;
		if (parent)
		{
			if ((!parent->wide && menuManager.mousePos[0] < parent->pos[0]) ||
				menuManager.mousePos[1] < parent->pos[1] ||
				(!parent->wide && menuManager.mousePos[0] > parent->pos[0] + parent->size[0]) ||
				menuManager.mousePos[1] > parent->pos[1] + parent->size[1])
			{
				canBeOver = false;
			}
		}
		if (localMousePos[0] >= 0 &&
			localMousePos[0] < size[0] &&
			localMousePos[1] >= 0 &&
			localMousePos[1] < size[1] && canBeOver)
		{
			if (!partOfScroll && enable)
			{
				if (dkiGetMouseWheelVel() < 0)
				{
					if (vscrollB2) Hold(vscrollB2);
				}
				else if (dkiGetMouseWheelVel() > 0)
				{
					if (vscrollB1) Hold(vscrollB1);
				}
			}
			if (menuManager.hoveringControl == 0) menuManager.hoveringControl = this;
			if (!mouseOver && enable)
			{
				if (listener) listener->MouseEnter(this);
				if (parent)
				{
					if (parent->selectableChildren && !partOfScroll)
					{
						if (parent->listener) parent->listener->MouseEnter(parent);
					}
				}
			}
			mouseOver = true;
			if (parent && enable)
			{
				if (parent->selectableChildren && !partOfScroll)
				{
					parent->hoveringChild = this;
				}
			}

			//--- Do we mouse down?
			if ((gameVar.cl_enableXBox360Controller &&
				dkiGetState(DKI_JOY_BUTTON1) == DKI_DOWN) ||

				(!gameVar.cl_enableXBox360Controller && 
				(dkiGetState(DKI_MOUSE_BUTTON1) == DKI_DOWN && enable && !haveFocus())))
			{
				if (parent)
				{
					if (parent->selectableChildren && !partOfScroll)
					{
						parent->selectedChild = this;
						parent->selectedIndex = 0;
						for (i=0;i<(int)parent->children.size();++i)
						{
							if (parent->children[i] == this)
							{
								parent->selectedIndex = i - 2;
								break;
							}
						}
						if (parent->listener) parent->listener->Click(parent);
						if (listener) listener->DbClick(this);
					}
					else if (parent->parent)
					{
						if (parent->parent->selectableChildren && !partOfScroll)
						{
							parent->parent->selectedChild = parent;
							parent->parent->selectedIndex = 0;
							for (i=0;i<(int)parent->parent->children.size();++i)
							{
								if (parent->parent->children[i] == parent)
								{
									parent->parent->selectedIndex = i - 2;
									break;
								}
							}
							if (parent->parent->listener) parent->parent->listener->Click(parent->parent);
							if (parent->listener) parent->listener->DbClick(parent);
						}
					}
				}
				hoverFreq = .4f;
				menuManager.activeControl = this;
				mouseDownPos = menuManager.mousePos;
				lastMousePosD = mouseDownPos;
				downPos = localPos;
				if (listener) listener->MouseDown(this);
				if (listener) listener->Hold(this);

				//--- If we are a EDIT box, we get into edit mode
				if (editable)
				{
					menuManager.activeControl = 0;
					set("%s", text.s);
					giveFocus();
				}
				return;
			}
		}
		else
		{
			hoveringChild = 0;
			if (mouseOver)
			{
				if (listener) listener->MouseLeave(this);
			}
			mouseOver = false;
		}
	}

	if (menuManager.activeControl == this && enable)
	{
		if (lastMousePosD != menuManager.mousePos)
		{
			lastMousePosD = menuManager.mousePos;
			if (listener) listener->MouseMove(this);

			if (slider)
			{
				int inSliderPos = menuManager.mousePos[0] - pos[0] - 5;
				float percent = (float)inSliderPos / (float)(size[0] - 10);
				if (percent < 0) percent = 0;
				if (percent > 1) percent = 1;
				value = valueMin + (int)((float)(valueMax - valueMin) * percent);
				if (listener) listener->Validate(this);
			}
		}

		if ((gameVar.cl_enableXBox360Controller &&
				dkiGetState(DKI_JOY_BUTTON1) == DKI_UP) ||

			(!gameVar.cl_enableXBox360Controller && 
				dkiGetState(DKI_MOUSE_BUTTON1) == DKI_UP))
		{
			hoverFreq = .1f;
			menuManager.activeControl = 0;
			if (mouseOver)
			{
				if (style == "CHECK")
				{
					if (m_radios.size() > 0)
					{
						check = true;
						int i;
						for (i=0;i<(int)m_radios.size();++i)
						{
							m_radios[i]->check = false;
						}
					}
					else
					{
						check = !check;
					}
				}
				if (listener) listener->MouseUp(this);
				if (listener) listener->Click(this);
				if (style == "KEY")
				{
					menuManager.activeControl = 0;
					set("%s", text.s);
					giveFocus();
				}
			}
			else
			{
				if (listener) listener->MouseUp(this);
			}
		}

		if (mouseOver)
		{
			hoverFreq -= delay;
			if (hoverFreq <= 0)
			{
				hoverFreq = .1f;
				if (listener) listener->Hold(this);
			}
		}
	}

	if (lastPos != localPos)
	{
		lastPos = localPos;
		if (listener) listener->Move(this);
		if (parent) parent->updateScrollRect();
	}

	if (lastSize != size)
	{
		lastSize = size;
		if (listener) listener->Resize(this);
		if (parent) parent->updateScrollRect();
	}

	//--- Si on a le focus
	if (haveFocus())
	{
		if (style == "KEY")
		{
			int key = 0;
			if ((key = dkiGetFirstDown()) != DKI_NOKEY)
			{
				text = keyManager.getKeyName(key);
				selectedIndex = key;
				menuManager.activeControl = 0;
				loseFocus();
				if (listener && enable) listener->Validate(this);	
			}
		}
	}

	//--- We are writting
	if ((haveFocus() && 
		
		((dkiGetState(DKI_JOY_BUTTON1) == DKI_DOWN && gameVar.cl_enableXBox360Controller) ||
		(dkiGetState(DKI_MOUSE_BUTTON1) == DKI_DOWN && !gameVar.cl_enableXBox360Controller)))
		
		|| isActivated())
	{
		loseFocus();
		text.set("%s", s);
		if (style == "SPIN")
		{
			value = text.toInt();
			if (value < valueMin) value = valueMin;
			if (value > valueMax) value = valueMax;
			text = CString() + value;
		}
		if (listener && enable) listener->Validate(this);	
	}
}


void CControl::updateScrollRect()
{
	if (!scrolls)
	{
		if (vscroll)
			vscroll->visible = false;
		if (hscroll)
			hscroll->visible = false;
		return;
	}
	if (!partOfScroll)
	{
		scrollSize.set(0,0);
		scrollOrigin.set(0,0);
		CVector2i rect[2];
		for (int i=0;i<(int)children.size();++i)
		{
			if (!children[i]->partOfScroll)
			{
				if (rect[0][0] > children[i]->localPos[0]) rect[0][0] = children[i]->localPos[0];
				if (rect[0][1] > children[i]->localPos[1]) rect[0][1] = children[i]->localPos[1];
				if (rect[1][0] < children[i]->localPos[0] + children[i]->size[0]) rect[1][0] = children[i]->localPos[0] + children[i]->size[0];
				if (rect[1][1] < children[i]->localPos[1] + children[i]->size[1]) rect[1][1] = children[i]->localPos[1] + children[i]->size[1];
			}
		}

		scrollOrigin = rect[0];
	//	rect[1] -= size;
		scrollSize = (rect[1] - rect[0]) - size;

		if (scrollOrigin[0] > 0) scrollOrigin[0] = 0;
		if (scrollOrigin[1] > 0) scrollOrigin[1] = 0;

		if (scrollPos[0] > scrollOrigin[0] + scrollSize[0]) scrollPos[0] = scrollOrigin[0] + scrollSize[0];
		if (scrollPos[1] > scrollOrigin[1] + scrollSize[1]) scrollPos[1] = scrollOrigin[1] + scrollSize[1];
		if (scrollPos[0] < scrollOrigin[0]) scrollPos[0] = scrollOrigin[0];
		if (scrollPos[1] < scrollOrigin[1]) scrollPos[1] = scrollOrigin[1];

		if (scrollSize[0] > 0)
		{
			if (hscroll && hscrollBar) 
			{
				scrollSize[0] += 40;
				hscroll->visible = true;
				hscrollBar->size[0] = (int)(((float)size[0] / (float)(rect[1][0] - rect[0][0])) * (float)(hscroll->size[0] - 40));

				if (hscrollBar->size[0] < 20) hscrollBar->size[0] = 20;
			}
		}
		else
		{
			if (scrollSize[0] < 0) scrollSize[0] = 0;
			if (hscroll) hscroll->visible = false;
		}

		if (scrollSize[1] > 0) 
		{
			if (vscroll && vscrollBar) 
			{
				scrollSize[1] += 40;
				vscroll->visible = true;
				vscrollBar->size[1] = (int)(((float)size[1] / (float)(rect[1][1] - rect[0][1])) * (float)(vscroll->size[1] - 40));

				if (vscrollBar->size[1] < 20) vscrollBar->size[1] = 20;
			}
		}
		else
		{
			if (scrollSize[1] < 0) scrollSize[1] = 0;
			if (vscroll) vscroll->visible = false;
		}
	}
}


extern bool enableShadow;
#include "Console.h"
//
//--- Render
//
void CControl::render()
{
	if (!visible) return;
//	console->add(CString("render control at : %i, %i, %i", this, pos[0], pos[1]));

	//--- Ouff, méchante job de clamping à faire icite
	Rect[0] = pos[0];
	Rect[1] = pos[1];
	Rect[2] = size[0];
	Rect[3] = size[1];

	if (wide)
	{
		Rect[0] = 0;
		Rect[2] = (int)ui::gridWidth();
	}
	if (parent)
	{
		if (Rect[0] < parent->Rect[0])
		{
			Rect[0] = parent->Rect[0];
		}
		if (Rect[1] < parent->Rect[1])
		{
			Rect[1] = parent->Rect[1];
		}
		if (Rect[0] + Rect[2] > parent->Rect[0] + parent->Rect[2])
		{
			Rect[2] = parent->Rect[0] + parent->Rect[2] - Rect[0];
		}
		if (Rect[1] + Rect[3] > parent->Rect[1] + parent->Rect[3])
		{
			Rect[3] = parent->Rect[1] + parent->Rect[3] - Rect[1];
		}
	}

	if (Rect[2] <= 0) return;
	if (Rect[3] <= 0) return;


	dkfBindFont(font);

	//--- Render it! Easy stuff
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glPushAttrib(GL_SCISSOR_BIT | GL_ENABLE_BIT | GL_CURRENT_BIT);
	glEnable(GL_SCISSOR_TEST);

	ui::scissor((float)Rect[0], (float)Rect[1], (float)Rect[2], (float)Rect[3]);

	renderLook();

	//--- Childs
	for (int i = (int)children.size() - 1; i >= 0; --i)
	{
		if (!children[i]->visible)
			continue;
		children[i]->render();
	}

	if (parent)
	{
		// list rows (ROBO-263): the selected one with an amber bar, the hovered one lighter
		if (parent->selectedChild == this)
			ui::kit::flat((float)pos[0], (float)pos[1], 4 * ui::kit::R, (float)size[1], ui::kit::AMBER);
		else if (parent->hoveringChild == this)
			ui::kit::flat((float)pos[0], (float)pos[1], (float)size[0], (float)size[1], ui::kit::INK, .07f);
	}

	glPopAttrib();
}

CControl* CControl::addText(CVector2i at, CVector2i extent, const CString& label, float em, int face)
{
	CControl* child = new CControl(this, at, extent, label, listener, "LABEL");
	child->fontSize = em;
	child->fontFace = face;
	return child;
}

// The noir look of each style (ROBO-263, UiKit.h): geometry and behaviour stay the control's own
void CControl::renderLook()
{
	namespace k = ui::kit;
	const float x = (float)pos[0], y = (float)pos[1], w = (float)size[0], h = (float)size[1];
	const bool hot = (menuManager.hoveringControl == this || menuManager.activeControl == this) && isHoverable && enable;
	const k::State state = !enable ? k::DISABLED : haveFocus() ? k::FOCUS
											   : hot		   ? k::HOVER
											   : defaultButton ? k::FOCUS
															   : k::NORMAL;

	// what the control shows: the text being typed while it has focus, stars for a password
	CString shown = haveFocus() ? CString("%s", s) : text;
	if (password)
	{
		const int n = shown.len();
		shown = "";
		for (int i = 0; i < n; ++i)
			shown += "*";
	}

	const bool hint = shown.isNull() && !haveFocus() && !placeholder.isNull();
	if (hint)
		shown = placeholder;
	bool drawText = !shown.isNull() || haveFocus();
	// a cut label under the mouse gives the tooltip its full text, disabled or current tab included (ROBO-319)
	k::setPointerOver(menuManager.hoveringControl == this);
	if (!noFill)
	{
		if (style == "BUTTON" && look == LOOK_TAB)
		{
			// the current tab is the disabled one (CMainTab::showTab)
			k::tab(text.s, x, y, w, !enable ? k::ACTIVE : hot ? k::HOVER
															  : k::NORMAL,
				   h * .68f);
			drawText = false;
		}
		else if (style == "BUTTON")
		{
			CString label = text;
			bv2::upperFontText(label.s);
			const k::Kind kind = look == LOOK_PRIMARY ? k::PRIMARY : look == LOOK_DESTRUCTIVE ? k::DESTRUCTIVE
																							  : k::SECONDARY;
			k::button(label.s, x, y, w, h, kind, check ? k::ACTIVE : state, label.isNull() || icon.isNull() ? nullptr : icon.s);
			if (label.isNull() && !icon.isNull())
			{
				const float g = std::min(w, h) * .8f;
				k::glyph(icon.s, x + (w - g) / 2, y + (h - g) / 2, g, enable ? k::INK : k::DIM);
			}
			drawText = false;
		}
		else if (style == "KEY")
		{
			k::chip(shown.s, x, y, w, h, state);
			drawText = false;
		}
		else if (isCheckBox)
		{
			const float s27 = 27 * k::R;
			k::check(x, y + (h - s27) / 2, check, state);
			if (!text.isNull()) // a round 7 check carries its label on the right (ROBO-263)
				k::text(text.s, x + 39 * k::R, y + (h - s27) / 2 - k::R, 24 * k::R, k::BODY, enable ? k::INK : k::DIM);
			drawText = false;
		}
		else if (style == "EDIT")
			k::field("", x, y, w, h, state);
		else if (style == "SPIN")
			k::field("", x, y, w, h, state, k::FIELD_NUMBER);
		else if (style == "LISTBOX")
			k::plate(x, y, w, h, k::PANEL, &k::STEEL, .88f);
		else if (style == "FRAME")
			k::plate(x, y, w, h, k::PANEL, &k::STEEL, .93f);
		else if (style == "SEPARATOR" || style == "SEPARATOR_THIN")
			k::line(x, y + h / 2, x + w);
		else if (!frame3D && !frame2D && !slider && style != "LABEL")
			k::flat(x, y, w, h, k::Colour{backColor[0], backColor[1], backColor[2]});
	}

	if (texture && !superPanel)
	{
		if (useTextureCorner)
		{
			glColor4f(imgColor[0], imgColor[1], imgColor[2], enable ? 1 : .15f);
			glPushAttrib(GL_ENABLE_BIT);
			glEnable(GL_TEXTURE_2D);
			glBindTexture(GL_TEXTURE_2D, texture);
			draw::begin(draw::QUADS);
			draw::texCoord(0.0f, textureCorner[1]);
			draw::vertex(pos[0], pos[1]);
			draw::texCoord(0.0f, 0.0f);
			draw::vertex(pos[0], pos[1] + size[1]);
			draw::texCoord(textureCorner[0], 0.0f);
			draw::vertex(pos[0] + size[0], pos[1] + size[1]);
			draw::texCoord(textureCorner[0], textureCorner[1]);
			draw::vertex(pos[0] + size[0], pos[1]);
			draw::end();
			glPopAttrib();
		}
		else
		{
			glColor4f(imgColor[0], imgColor[1], imgColor[2], enable ? 1 : .15f);
			if (perfectFitTexture)
				renderTexturedQuad(pos[0], pos[1], size[0], size[1], texture);
			else
				renderTexturedQuadSmooth(pos[0], pos[1], size[0], size[1], texture);
		}
	}

	if (listener)
		listener->Paint(this);
	k::setPointerOver(false);

	if (slider)
	{
		const float f = valueMax > valueMin ? (float)(value - valueMin) / (float)(valueMax - valueMin) : 0;
		k::slider(f, x, y + (h - 42 * k::R) / 2, w, state);
		drawText = false;
	}

	if (!drawText)
		return;

	// legacy sizes were babo.tga line heights; titles (30 and up) take Teko, the rest Barlow
	const bool title = textSize >= 30;
	const float size = fontSize > 0 ? fontSize : title ? textSize * .71f
													   : textSize * .56f;
	const k::Face face = fontSize > 0 ? (k::Face)fontFace : title ? k::HEADING
																  : k::BODY;
	const float inset = (style == "EDIT" || style == "SPIN") ? 12 * k::R : 3;
	const int column = textAlign % 3, row = textAlign / 3; // left, centre, right; top, middle, bottom
	const float tx = column == 0 ? x + inset : column == 1 ? x + w / 2
														   : x + w - inset;
	const float ty = row == 0 ? y + 3 : row == 1 ? y + (h - 1.1f * size) / 2
												 : y + h - 1.1f * size - 3;
	const k::Align align = column == 0 ? k::LEFT : column == 1 ? k::CENTRE
															   : k::RIGHT;
	const k::Colour ink = !enable || fontDim || hint ? k::DIM : k::INK;
	const float width = k::text(shown.s, tx, ty, size, face, ink, align);
	if (haveFocus() && m_cursorAnim < .5f)
	{
		CString before("%s", s);
		before.resize(m_cursorPos);
		const float left = align == k::LEFT ? tx : align == k::CENTRE ? tx - width / 2
																	  : tx - width;
		k::text("_", left + k::textWidth(before.s, size, face), ty, size, face, k::AMBER);
	}
}

void CControl::updateScrollBarPos()
{
//	vscrollBar->size[1] = (int)(((float)size[1] / (float)(rect[1][1] - rect[0][1])) * (float)(vscroll->size[1] - 40));
//	if (vscrollBar->size[1] < 20) vscrollBar->size[1] = 20;

	//--- Quel % on est
	float percent = (float)(scrollPos[1] - scrollOrigin[1]) / (float)scrollSize[1];
	vscrollBar->localPos[1] = (int)(((float)(vscroll->size[1] - 40) - (float)vscrollBar->size[1]) * percent) + 20;

	//--- Quel % on est
	percent = (float)(scrollPos[0] - scrollOrigin[0]) / (float)scrollSize[0];
	hscrollBar->localPos[0] = (int)(((float)(hscroll->size[0] - 40) - (float)hscrollBar->size[0]) * percent) + 20;
}




//
// Pour le scrolling
//
void CControl::MouseDown(CControl * control)
{
}
void CControl::MouseUp(CControl * control)
{
}
void CControl::MouseMove(CControl * control)
{
	if (control == vscrollBar)
	{
		//--- Get the movement
		int diff = menuManager.mousePos[1] - vscrollBar->mouseDownPos[1];
		vscrollBar->localPos[1] = vscrollBar->downPos[1] + diff;

		//--- Clamp up and down
		if (vscrollBar->localPos[1] < 20) vscrollBar->localPos[1] = 20;
		if (vscrollBar->localPos[1] + vscrollBar->size[1] > vscroll->size[1] - 20)
			vscrollBar->localPos[1] = vscroll->size[1] - 20 - vscrollBar->size[1];

		//--- Set the corresponding heigh percentage
		float percent = (float)(vscrollBar->pos[1] - vscroll->pos[1] - 20) / ((float)(vscroll->size[1] - 40) - vscrollBar->size[1]);
		scrollPos[1] = (int)((float)scrollSize[1] * percent) + scrollOrigin[1];
		if (scrollPos[1] < scrollOrigin[1]) scrollPos[1] = scrollOrigin[1];
		if (scrollPos[1] > scrollOrigin[1] + scrollSize[1]) scrollPos[1] = scrollOrigin[1] + scrollSize[1];
	}
	if (control == hscrollBar)
	{
		//--- Get the movement
		int diff = menuManager.mousePos[0] - hscrollBar->mouseDownPos[0];
		hscrollBar->localPos[0] = hscrollBar->downPos[0] + diff;

		//--- Clamp up and down
		if (hscrollBar->localPos[0] < 20) hscrollBar->localPos[0] = 20;
		if (hscrollBar->localPos[0] + hscrollBar->size[0] > hscroll->size[0] - 20)
			hscrollBar->localPos[0] = hscroll->size[0] - 20 - hscrollBar->size[0];

		//--- Set the corresponding heigh percentage
		float percent = (float)(hscrollBar->pos[0] - hscroll->pos[0] - 20) / ((float)(hscroll->size[0] - 40) - hscrollBar->size[0]);
		scrollPos[0] = (int)((float)scrollSize[0] * percent) + scrollOrigin[0];
		if (scrollPos[0] < scrollOrigin[0]) scrollPos[0] = scrollOrigin[0];
		if (scrollPos[0] > scrollOrigin[0] + scrollSize[0]) scrollPos[0] = scrollOrigin[0] + scrollSize[0];
	}
}
void CControl::Click(CControl * control)
{
}
void CControl::DbClick(CControl * control)
{
}
void CControl::Hold(CControl * control)
{
	if (control == spinU)
	{
		value++;
		if (value > valueMax) value = valueMax;
		text = CString() + value;
		if (listener) listener->Validate(this);
	}
	if (control == spinD)
	{
		value--;
		if (value < valueMin) value = valueMin;
		text = CString() + value;
		if (listener) listener->Validate(this);
	}
	if (control == hscrollB1)
	{
		scrollPos[0] -= 50;
		if (scrollPos[0] < scrollOrigin[0]) scrollPos[0] = scrollOrigin[0];
		updateScrollBarPos();
	}
	if (control == hscrollB2)
	{
		scrollPos[0] += 50;
		if (scrollPos[0] > scrollOrigin[0] + scrollSize[0]) scrollPos[0] = scrollOrigin[0] + scrollSize[0];
		updateScrollBarPos();
	}
	if (control == hscroll)
	{
		//--- Are we bellow or over the scroll bar
		if (menuManager.mousePos[0] < hscrollBar->pos[0])
		{
			scrollPos[0] -= size[0] - 40;
			if (scrollPos[0] < scrollOrigin[0]) scrollPos[0] = scrollOrigin[0];
		}
		else
		{
			scrollPos[0] += size[0] - 40;
			if (scrollPos[0] > scrollOrigin[0] + scrollSize[0]) scrollPos[0] = scrollOrigin[0] + scrollSize[0];
		}
		updateScrollBarPos();
	}
	if (control == vscrollB1)
	{
		scrollPos[1] -= 50;
		if (scrollPos[1] < scrollOrigin[1]) scrollPos[1] = scrollOrigin[1];
		updateScrollBarPos();
	}
	if (control == vscrollB2)
	{
		scrollPos[1] += 50;
		if (scrollPos[1] > scrollOrigin[1] + scrollSize[1]) scrollPos[1] = scrollOrigin[1] + scrollSize[1];
		updateScrollBarPos();
	}
	if (control == vscroll)
	{
		//--- Are we bellow or over the scroll bar
		if (menuManager.mousePos[1] < vscrollBar->pos[1])
		{
			scrollPos[1] -= size[1] - 40;
			if (scrollPos[1] < scrollOrigin[1]) scrollPos[1] = scrollOrigin[1];
		}
		else
		{
			scrollPos[1] += size[1] - 40;
			if (scrollPos[1] > scrollOrigin[1] + scrollSize[1]) scrollPos[1] = scrollOrigin[1] + scrollSize[1];
		}
		updateScrollBarPos();
	}
}


#endif

