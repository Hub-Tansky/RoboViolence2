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
#include "Paths.h"
#	include "Lang.h"
#	include "UiGrid.h"
#	include "UiKit.h"
#	include "Editor.h"
#	include "Console.h"
#	include "CMenuManager.h"
#	include "FileIO.h"
#	include "Game.h"
#	include "MapThemes.h"
#	include <algorithm>
#	include <memory>
#	include "EditorTools.h"
#	include "EditorDialogs.h"
#	include "Scene.h"

extern Scene * scene;

Editor2::Editor2(CString mapName, unsigned int font, int sizeX, int sizeY)
	: needToShutDown(false), map(0), active(0), editorRoot(0), activeDialog(0), inFrameFor(1.0f), mouseInMenu(false), isDirty(false), saveAsPending(false)
{
	if (mapName.len() > 15)
		mapName.resize(15);
	else if (mapName.isNull()) 
	{
		needToShutDown = true;
		return;
	}

	// Lets ensure that the maps size in the interval [16; 64]
	// (i think this interval covers it all)
	
	if(sizeX < 16)
		sizeX = 16;
	else if(sizeX > 64)
		sizeX = 64;

	if(sizeY < 16)
		sizeY = 16;
	else if(sizeY > 64)
		sizeY = 64;
	
	map = new Map(mapName, 0, font, true, sizeX, sizeY);
	if (!map->isValid)
	{
		ZEVEN_SAFE_DELETE(map);
		needToShutDown = true;
		return;
	}
	dkcJumpToFrame(0);

	// Create and initialize the tools
	tools.push_back(new ToolGround());
	tools.push_back(new ToolSplat());
	tools.push_back(new ToolWall(1));
	tools.push_back(new ToolWall(2));
	tools.push_back(new ToolWall(3));
	tools.push_back(new ToolWall(4));
	tools.push_back(new ToolWall(5));
	tools.push_back(new ToolFlag(1));
	tools.push_back(new ToolFlag(0));
	tools.push_back(new ToolBomb(0));
	tools.push_back(new ToolBomb(1));
	tools.push_back(new ToolSpawn(ToolSpawn::SPAWN_COMMON));
	tools.push_back(new ToolSpawn(ToolSpawn::SPAWN_RED));
	tools.push_back(new ToolSpawn(ToolSpawn::SPAWN_BLUE));
	tools.push_back(new ToolAddLine(ToolAddLine::LINE_HORIZONTAL));
	tools.push_back(new ToolAddLine(ToolAddLine::LINE_VERTICAL));
	tools.push_back(new ToolRemoveLine(ToolRemoveLine::LINE_HORIZONTAL));
	tools.push_back(new ToolRemoveLine(ToolRemoveLine::LINE_VERTICAL));
	tools.push_back(new ToolDecor()); // TOOL_DECOR

	// Editor root
	editorRoot = new CControl();
	editorRoot->font = font;
	editorRoot->size.set(800,600);
	editorRoot->backColor.set(.3f,.5f,.8f);
	editorRoot->foreColor.set(1,1,1);
	editorRoot->textShadow = true;
	editorRoot->noFill = true;

	// GUI round 7, S10 (ROBO-263): the map fills the screen, the tools sit in a panel on the right
	using ui::kit::u;
	editorRoot->wide = true;
	editorRoot->listener = this;
	frameMain = new CControl(editorRoot, CVector2i(800 - u(652), u(33)), CVector2i(u(616), u(1014)), "", this, "FRAME");
	btn_file = new CControl(frameMain, CVector2i(u(343), u(24)), CVector2i(u(79), u(45)), lang::tr("lang_editor_file"), this, "BUTTON");
	btn_quit = new CControl(frameMain, CVector2i(u(433), u(24)), CVector2i(u(154), u(45)), lang::tr("lang_editor_exitEditor"), this, "BUTTON");
	btn_terrain = new CControl(frameMain, CVector2i(u(29), u(94)), CVector2i(u(119), u(44)), lang::tr("lang_editor_terrain"), this, "BUTTON");
	btn_objects = new CControl(frameMain, CVector2i(u(153), u(94)), CVector2i(u(141), u(44)), lang::tr("lang_editor_gameplay"), this, "BUTTON");
	btn_size = new CControl(frameMain, CVector2i(u(299), u(94)), CVector2i(u(166), u(44)), lang::tr("lang_editor_mapSettings"), this, "BUTTON");
	for (CControl* tab : {btn_terrain, btn_objects, btn_size})
		tab->look = CControl::LOOK_TAB;

	// the File menu opens under its button. It and the tabs come before the pages: children take the mouse in order,
	// and a page covers the whole panel
	frameFile = new CControl(frameMain, CVector2i(u(343), u(73)), CVector2i(u(180), u(192)), "", this, "FRAME");
	btn_new = new CControl(frameFile, CVector2i(u(8), u(8)), CVector2i(u(164), u(40)), "", this, "BUTTON");
	btn_open = new CControl(frameFile, CVector2i(u(8), u(52)), CVector2i(u(164), u(40)), "", this, "BUTTON");
	btn_save = new CControl(frameFile, CVector2i(u(8), u(96)), CVector2i(u(164), u(40)), "", this, "BUTTON");
	btn_saveAs = new CControl(frameFile, CVector2i(u(8), u(140)), CVector2i(u(164), u(40)), "", this, "BUTTON");

	// one page per tab
	for (CControl** frame : {&frameTerrain, &frameObjects, &frameSize})
	{
		*frame = new CControl(frameMain, CVector2i(0, 0), frameMain->size, "", this, "FRAME");
		(*frame)->scrolls = false;
	}
	CControl** rows[] = {&btn_ground, &btn_alternative, &btn_block1, &btn_block2, &btn_block3, &btn_block4, &btn_block5,
						 &btn_spawn, &btn_blueSpawn, &btn_redSpawn, &btn_blueFlag, &btn_redFlag, &btn_bombSite1, &btn_bombSite2,
						 &btn_insertLineH, &btn_insertLineV, &btn_removeLineH, &btn_removeLineV};
	for (int i = 0; i < 18; ++i)
	{
		CControl* frame = i < 7 ? frameTerrain : i < 14 ? frameObjects
														: frameSize;
		const int row = i < 7 ? i : i < 14 ? i - 7
										   : i - 14,
				  top = i < 14 ? u(241) : u(400);
		*rows[i] = new CControl(frame, CVector2i(u(29), top + row * u(65)), CVector2i(u(558), u(54)), "", this, "BUTTON");
	}
	btn_decor = new CControl(frameTerrain, CVector2i(u(29), u(241) + 7 * u(65)), CVector2i(u(558), u(54)), "", this, "BUTTON");
	btn_theme = new CControl(frameSize, CVector2i(u(29), u(260)), CVector2i(u(558), u(46)), "", this, "BUTTON");
	btn_clearMap = new CControl(frameSize, CVector2i(u(29), u(680)), CVector2i(u(180), u(48)), lang::tr("lang_editor_clearMap"), this, "BUTTON");
	btn_clearMap->look = CControl::LOOK_DESTRUCTIVE;

	for (CControl* control : {frameMain, frameTerrain, frameObjects, frameSize, frameFile, btn_ground, btn_alternative, btn_block1,
							  btn_block2, btn_block3, btn_block4, btn_block5, btn_decor, btn_spawn, btn_blueSpawn, btn_redSpawn, btn_blueFlag, btn_redFlag, btn_bombSite1,
							  btn_bombSite2, btn_insertLineH, btn_insertLineV, btn_removeLineH, btn_removeLineV, btn_theme, btn_new, btn_open, btn_save, btn_saveAs})
		control->noFill = true; // drawn by Paint
	ShowFrame(frameTerrain);
	ShowFrame(0);

	if((0 <= active) && (active <= tools.size()))
	{
		tools[active]->NotifyActivate(true);
	}
}

Editor2::~Editor2()
{
	if (active < tools.size()) // empty when the constructor gave up on an invalid map (ROBO-353)
	{
		tools[active]->NotifyActivate(false);
	}
	// destroy everything
	delete map;
	delete editorRoot;
	for(std::vector< ITool* >::iterator i = tools.begin(); i != tools.end(); ++i)
	{
		delete (*i);
	}

//	scene->createMenu();

	scene->mainTab->recreateHost();

	//--- Recreate the host tab
}

void Editor2::ActivateTool(std::vector< ITool* >::size_type tool)
{
	if((0 <= tool) && (tool <= tools.size()))
	{
		if((0 <= active) && (active <= tools.size()))
		{
			tools[active]->NotifyActivate(false);
		}
		active = tool;
		tools[active]->NotifyActivate(true);
	}
}

bool Editor2::isCursorInControl(CControl * control) const
{
	return 
		control->visible &&
		(
			(control->pos[0] <= menuManager.mousePos[0]) && (menuManager.mousePos[0] <= (control->pos[0] + control->size[0])) &&
			(control->pos[1] <= menuManager.mousePos[1]) && (menuManager.mousePos[1] <= (control->pos[1] + control->size[1]))
		);
}

bool Editor2::isCursorInFrame(float delay)
{
	inFrameFor += delay;
	bool inFrame = isCursorInControl(frameMain) || isCursorInControl(frameFile);
	if(inFrame)
	{
		inFrameFor = 0.0f;
	}
	return (inFrameFor < 0.2f);
}

void Editor2::ShowFrame(CControl * frame)
{
	// the File menu toggles, a tab's page replaces the current one; 0 closes the File menu
	if (!frameFile)
		return; // before the panel exists
	frameFile->visible = frame == frameFile;
	if (!frame || frame == frameFile)
		return;
	frameTerrain->visible = frame == frameTerrain;
	frameObjects->visible = frame == frameObjects;
	frameSize->visible = frame == frameSize;
	btn_terrain->enable = !frameTerrain->visible; // the current tab is the disabled one
	btn_objects->enable = !frameObjects->visible;
	btn_size->enable = !frameSize->visible;
}

void Editor2::update(float delay)
{
	if (activeDialog == 0 && saveAsPending)
	{
		saveAsPending = false;
		activeDialog = new SaveAsMapDialog(this, editorRoot->font, map->author_name, map->mapName);
	}
	if(activeDialog != 0)
	{
		//activeDialog->update(delay);
		if(activeDialog->state != StateNothing)
		{
			menuManager.hideDialog(true);
			activeDialog = 0;
		}
		else
			return;
	}
	menuManager.update(delay, editorRoot);

	// Don't process clicks if in the menu area
	mouseInMenu = isCursorInFrame(delay);

	if (map && !console->isActive())
	{
		// Weather update
		if (map->m_weather)
			map->m_weather->update(delay, map);
		// Tool update
		if ((0 <= this->active) && (this->active < tools.size()) && !mouseInMenu)
		{
			if (dkiGetState(DKI_MOUSE_BUTTON1) && !mouseInMenu)
			{
				tools.at(active)->LeftClick(this, delay);
				//ShowFrame(0);
			}
			if (dkiGetState(DKI_MOUSE_BUTTON2) && !mouseInMenu)
			{
				tools.at(active)->RightClick(this, delay);
				//ShowFrame(0);
			}
			if (dkiGetState(DKI_MOUSE_BUTTON3) && !mouseInMenu)
			{
				tools.at(active)->MiddleClick(this, delay);
				//ShowFrame(0);
			}
		}
		// Hotkeys
		if (dkiGetState(DIK_G))
		{
			Click(btn_ground);
		}
		if (dkiGetState(DIK_H))
		{
			Click(btn_alternative);
		}
		if (dkiGetState(DIK_1))
		{
			Click(btn_block1);
		}
		if (dkiGetState(DIK_2))
		{
			Click(btn_block2);
		}
		if (dkiGetState(DIK_3))
		{
			Click(btn_block3);
		}
		if (dkiGetState(DIK_4))
		{
			Click(btn_block4);
		}
		if (dkiGetState(DIK_5))
		{
			Click(btn_block5);
		}
		if (dkiGetState(DIK_K))
		{
			Click(btn_decor);
		}
		if (dkiGetState(DIK_B))
		{
			Click(btn_blueFlag);
		}
		if (dkiGetState(DIK_N))
		{
			Click(btn_redFlag);
		}
		if (dkiGetState(DIK_T))
		{
			Click(btn_bombSite1);
		}
		if (dkiGetState(DIK_Y))
		{
			Click(btn_bombSite2);
		}
		if (dkiGetState(DIK_U))
		{
			Click(btn_spawn);
		}
		if (dkiGetState(DIK_J))
		{
			Click(btn_blueSpawn);
		}
		if (dkiGetState(DIK_M))
		{
			Click(btn_redSpawn);
		}
		if (dkiGetState(DIK_PGUP))
		{
			Click(btn_theme);
		}
		if (dkiGetState(DIK_ESCAPE))
		{
			Click(btn_quit);
		}
		// Movement
		if (dkiGetState(DIK_D))
		{
			map->camLookAt[0] += 20 * delay;
		}
		if (dkiGetState(DIK_A))
		{
			map->camLookAt[0] -= 20 * delay;
		}
		if (dkiGetState(DIK_W))
		{
			map->camLookAt[1] += 20 * delay;
		}
		if (dkiGetState(DIK_S))
		{
			map->camLookAt[1] -= 20 * delay;
		}
		map->update(delay, 0);
	}
}

void Editor2::render()
{
	dkoDisable(DKO_MULTIPASS);

	if (map)
	{
		// Position the camera
		glLoadIdentity();
		CVector3f up(0,1,1);
		normalize(up);
		if (gameVar.sv_topView)
		{
			gluLookAt(
				map->camPos[0], map->camPos[1], map->camPos[2], 
				map->camPos[0], map->camPos[1], 0, 
				up[0], up[1], up[2]);
		}
		else
		{
			gluLookAt(
				map->camPos[0], map->camPos[1]-4.0f, map->camPos[2], 
				map->camPos[0], map->camPos[1]-1.0f, 0, 
				up[0], up[1], up[2]);
		}

		// finding mouse position
		CVector2i res = dkwGetResolution();
		CVector2i mousePos = dkwGetCursorPos_main();

		if(gameVar.r_widescreen > 1)
			mousePos[0] = static_cast<int>(mousePos[0] * res[1]*1.333f / res[0] + (res[0] - res[1]*1.333f)/2); 

		mousePos[1] = res[1] - mousePos[1];
		CVector3f nearMouse = dkglUnProject(mousePos, 0.0f);
		CVector3f farMouse = dkglUnProject(mousePos, 1.0f);
		float percent = nearMouse[2] / (nearMouse[2] - farMouse[2]);
		mouseOnMap = nearMouse + (farMouse - nearMouse) * percent;
		cellCursor[0] = (int)mouseOnMap[0];
		cellCursor[1] = (int)mouseOnMap[1];
		if ((0 <= active) && (active < tools.size()))
		{
			tools.at(active)->ValidateCursor(cellCursor, map->size);
		}
		else
		{
			if (cellCursor[0] < 1) cellCursor[0] = 1;
			if (cellCursor[1] < 1) cellCursor[1] = 1;
			if (cellCursor[0] > map->size[0] - 2) cellCursor[0] = map->size[0] - 2;
			if (cellCursor[1] > map->size[1] - 2) cellCursor[1] = map->size[1] - 2;
		}

		glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);

			// Da Sun!
			glEnable(GL_LIGHTING);
			dkglSetPointLight(1, -1000, 1000, 2000, 1, 1, 1);

			/*if(gameVar.r_weatherEffects) {
				glEnable(GL_FOG);
				glFogi(GL_FOG_MODE, GL_LINEAR);
				glFogfv(GL_FOG_COLOR, map->fogColor.s);
				glFogf(GL_FOG_DENSITY, map->fogDensity);
				glFogf(GL_FOG_START, map->camPos[2] - map->fogStart);
				glFogf(GL_FOG_END, map->camPos[2] - map->fogEnd);
			}
			else*/
				glDisable(GL_FOG);

			// Render the map
			map->renderGround();

			// Render 3D map (do we still need this? really?!)
			if (map->dko_map)
			{
				glPushAttrib(GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_ENABLE_BIT);
				glDisable(GL_LIGHTING);
			//	glCullFace(GL_FRONT);
					glPushMatrix();
						glPolygonOffset(0,-.1f);
						glScalef(.1f,.1f,.1f);
						dkoRender(map->dko_map);

						glEnable(GL_POLYGON_OFFSET_FILL);

						glDepthFunc(GL_LEQUAL);
						glEnable(GL_BLEND);
						glBlendFunc(GL_DST_COLOR, GL_ZERO);
						dkoRender(map->dko_mapLM);
					glPopMatrix();
			//	glCullFace(GL_BACK);
				glPopAttrib();
			}

			// Render the bombs
			glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
				glDepthMask(GL_FALSE);
				glDisable(GL_LIGHTING);
				glEnable(GL_TEXTURE_2D);
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				map->renderBombMark();
			glPopAttrib();

			// Render flags, spawns and other shit
			map->renderMisc();

			if (!map->dko_map)
			{
				// Render shadows
				map->renderShadow();

				// Render walls
				map->renderWalls();
			}

			if (map->m_weather) map->m_weather->render();

		glPopAttrib();

		// Minimap
		renderMiniMap();

		if((activeDialog == 0) && !mouseInMenu)
		{
			// render active tool
			if((0 <= active) && (active < tools.size()))
				tools.at(active)->render(this);

		}
	}

	menuManager.render(editorRoot);
	/*if(activeDialog != 0)
	{
		activeDialog->render();
	}*/
}

void Editor2::renderMiniMap()
{
	CVector2i res(800, 600);
	ui::pushOrtho(ui::ANCHOR_LEFT); // bottom-left corner (ROBO-305)
	glPushAttrib((GLbitfield)GL_ENABLE_BIT | (GLbitfield)GL_CURRENT_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glBindTexture(GL_TEXTURE_2D, map->texMap);
	glPushMatrix();
	float scalar = 128.0f / (float)max(map->size[0], map->size[1]);
	glTranslatef(20, (float)res[1] - 20, 0);
	glScalef(scalar, -scalar, scalar); // Invert the Y axis
	glBegin(GL_QUADS);
	glColor4f(1, 1, 1, .5f);
	glTexCoord2f(0.0f, map->texMapSize[1]);
	glVertex2i(0, map->size[1]);
	glTexCoord2f(0.0f, 0.0f);
	glVertex2i(0, 0);
	glTexCoord2f(map->texMapSize[0], 0.0f);
	glVertex2i(map->size[0], 0);
	glTexCoord2f(map->texMapSize[0], map->texMapSize[1]);
	glVertex2i(map->size[0], map->size[1]);
	glEnd();
	if ((activeDialog == 0) && !mouseInMenu)
	{
		glTranslatef((float)cellCursor[0], (float)cellCursor[1], 0);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_TEXTURE_2D);
		glLineWidth(1);
		glColor3f(1, 1, 0);
		glBegin(GL_LINE_LOOP);
		glVertex2i(0, 1);
		glVertex2i(0, 0);
		glVertex2i(1, 0);
		glVertex2i(1, 1);
		glEnd();
	}
			glPopMatrix();
		glPopAttrib();
		ui::popOrtho();
}

bool Editor2::Open(CString mapName)
{
	std::unique_ptr<Map> opened(new Map(mapName, 0, editorRoot->font, true));
	if (!opened->isValid) // corrupt, unknown version or insane size: Map's early returns leave it unrenderable (ROBO-163)
	{
		console->add("\x4> Error opening map - invalid file.");
		return false;
	}
	delete map;
	map = opened.release();
	isDirty = false;
	return true;
}

bool Editor2::SaveOrSaveAs()
{
	if (Save(map->mapName))
		return true;
	saveAsPending = true;
	return false;
}

bool Editor2::Save(CString mapName)
{
    int i, j;
	if (!bv2::isMapName(mapName.s))
		return false;
	map->mapName = mapName;
	// On save la map dans ce cas!
	FileIO file(CString("%s", bv2::mapFileForWrite(mapName.s).c_str()), "wb");
	if (!file.isValid())
	{
		console->add("\x4> Error saving map");
		return false;
	}
	else
	{
		// 20203 version save
		// save version
		file.put((unsigned long)MAP_VERSION);
		// save author name
		char author_name_buffer[25] = {0};
		strncpy(author_name_buffer, map->author_name.s, 24);
		file.put(author_name_buffer, 25);
		// save theme and weather
		file.put(map->theme);
		file.put(map->weather);

		// map size
		file.put(map->size[0]);
		file.put(map->size[1]);

		// map cells
		for (j = 0; j < map->size[1]; ++j)
		{
			for (i = 0; i < map->size[0]; ++i)
			{
				unsigned int index = j * map->size[0] + i;
				// passable or not
				unsigned char data = 0;
				if (map->cells[index].passable)
					data = 128;
				data = data | (unsigned char)(map->cells[index].height);
				file.put(data);
				file.put((unsigned char)(map->cells[index].splater[1]*255.0f));
			}
		}

		// Trim duplicate spawns (if any) before saving
		std::vector<CVector3f> temp_spawns = map->dm_spawns;
		map->dm_spawns.clear();
		for(i = 0; i < (int)temp_spawns.size(); ++i)
		{
			if(std::find(map->dm_spawns.begin(), map->dm_spawns.end(), temp_spawns[i]) == map->dm_spawns.end())
			{
				map->dm_spawns.push_back(temp_spawns[i]);
			}
		}
		temp_spawns.clear();

		// now save the common spawns
		file.put((int)map->dm_spawns.size());
		for (i=0;i<(int)map->dm_spawns.size();++i) file.put(map->dm_spawns[i]);

		// save game-type specific data
		// although DM and TDM doesn't have any data, we put their ID's, too
		file.put((int)GAME_TYPE_DM);
		file.put((int)GAME_TYPE_TDM);
		// save CTF data
		file.put((int)GAME_TYPE_CTF);
		// flags
		file.put(map->flagPodPos[0]);
		file.put(map->flagPodPos[1]);
		// save CB data
		file.put((int)GAME_TYPE_SND);
		// bombs
		file.put(map->objective[0]);
		file.put(map->objective[1]);
		// Trim duplicate spawns (if any) before saving
		temp_spawns = map->blue_spawns;
		map->blue_spawns.clear();
		for(i = 0; i < (int)temp_spawns.size(); ++i)
		{
			if(std::find(map->blue_spawns.begin(), map->blue_spawns.end(), temp_spawns[i]) == map->blue_spawns.end())
			{
				map->blue_spawns.push_back(temp_spawns[i]);
			}
		}
		temp_spawns.clear();
		// now save the spawns
		file.put((int)map->blue_spawns.size());
		for (i=0;i<(int)map->blue_spawns.size();++i) file.put(map->blue_spawns[i]);
		// Trim duplicate spawns (if any) before saving
		temp_spawns = map->red_spawns;
		map->red_spawns.clear();
		for(i = 0; i < (int)temp_spawns.size(); ++i)
		{
			if(std::find(map->red_spawns.begin(), map->red_spawns.end(), temp_spawns[i]) == map->red_spawns.end())
			{
				map->red_spawns.push_back(temp_spawns[i]);
			}
		}
		temp_spawns.clear();
		// now save the spawns
		file.put((int)map->red_spawns.size());
		for (i=0;i<(int)map->red_spawns.size();++i) file.put(map->red_spawns[i]);
		// ROBO-298: the decoration section
		bv2::decor::writeOverrides(file, map->decorOverrides);

		isDirty = false;
	}
	return true;
}

namespace
{
	// The tool rows of the panel (S10): the button, its tool, label, hotkey and mark (colour 1 blue, 2 red)
	struct ToolRow
	{
		CControl* Editor2::* button;
		size_t tool;
		const char* label;
		const char* key;
		const char* mark;
		int colour;
	};
	const ToolRow TOOL_ROWS[] = {{&Editor2::btn_ground, 0, "lang_editor_flattenToGround", "G", "erase", 0},
								 {&Editor2::btn_alternative, 1, "lang_editor_paintTerrainTexture", "H", "brush", 0},
								 {&Editor2::btn_block1, 2, "lang_editor_wallHeight1", "1", "brush", 0},
								 {&Editor2::btn_block2, 3, "lang_editor_wallHeight2", "2", "brush", 0},
								 {&Editor2::btn_block3, 4, "lang_editor_wallHeight3", "3", "brush", 0},
								 {&Editor2::btn_block4, 5, "lang_editor_wallHeight4", "4", "brush", 0},
								 {&Editor2::btn_block5, 6, "lang_editor_wallHeight5", "5", "brush", 0},
								 {&Editor2::btn_decor, TOOL_DECOR, "lang_editor_decoration", "K", "brush", 0},
								 {&Editor2::btn_spawn, 11, "lang_editor_sharedSpawn", "U", "player", 0},
								 {&Editor2::btn_blueSpawn, 13, "lang_editor_blueSpawn", "J", "player", 1},
								 {&Editor2::btn_redSpawn, 12, "lang_editor_redSpawn", "M", "player", 2},
								 {&Editor2::btn_blueFlag, 8, "lang_editor_blueFlag", "B", "flag", 1},
								 {&Editor2::btn_redFlag, 7, "lang_editor_redFlag", "N", "flag", 2},
								 {&Editor2::btn_bombSite1, 9, "lang_editor_bombSite1", "T", "diamond", 0},
								 {&Editor2::btn_bombSite2, 10, "lang_editor_bombSite2", "Y", "diamond", 0},
								 {&Editor2::btn_insertLineH, 14, "lang_editor_insertARow", "", "up", 0},
								 {&Editor2::btn_insertLineV, 15, "lang_editor_insertAColumn", "", "right", 0},
								 {&Editor2::btn_removeLineH, 16, "lang_editor_removeARow", "", "down", 0},
								 {&Editor2::btn_removeLineV, 17, "lang_editor_removeAColumn", "", "left", 0}};
	const char* const FILE_ROWS[4] = {"lang_editor_new", "lang_editor_open", "lang_editor_save", "lang_editor_saveAs"};
}

void Editor2::Paint(CControl* control)
{
	namespace k = ui::kit;
	const float R = k::R, x = (float)control->pos[0], y = (float)control->pos[1], w = (float)control->size[0], h = (float)control->size[1];
	const bool hot = menuManager.hoveringControl == control;
	if (control == editorRoot)
	{
		// the panel keeps 36 px from the right edge (the root sits at the centre anchor)
		frameMain->localPos[0] = (int)(ui::gridWidth() - 652 * R) - control->pos[0];
		// top-left: the map, the cursor tile and the pan keys, over the live map
		k::text(map->mapName.s, 53 * R, 46 * R, 49 * R, k::HEADING, k::INK, k::LEFT, true);
		k::text(lang::format(lang::tr("lang_editor_cursorTile"), {{"x", std::to_string(cellCursor[0])}, {"y", std::to_string(cellCursor[1])}}).c_str(), 54 * R, 106 * R, 23 * R, k::BODY, k::INK, k::LEFT, true);
		const char* keys[4] = {"W", "A", "S", "D"};
		for (int i = 0; i < 4; ++i)
			k::chip(keys[i], (54.f + (float)i * 47) * R, 145 * R, 39 * R, 37 * R, k::NORMAL);
		k::text(lang::tr("lang_editor_pan"), 246 * R, 150 * R, 23 * R, k::BODY, k::INK, k::LEFT, true);
		return;
	}
	if (control == frameMain)
	{
		k::plate(x, y, w, h, k::PANEL, &k::STEEL, .975f);
		k::text(lang::tr("lang_menu_mapEditor"), x + 29 * R, y + 25 * R, 43 * R, k::HEADING);
		k::line(x + 29 * R, y + 145 * R, x + w - 29 * R);
		const char* section = frameTerrain->visible ? lang::tr("lang_editor_terrain") : frameObjects->visible ? lang::tr("lang_editor_gameplay")
																											  : lang::tr("lang_editor_mapSettings");
		k::text(section, x + 29 * R, y + 176 * R, 37 * R, k::HEADING);
		k::line(x + 29 * R, y + 219 * R, x + w - 29 * R);
		if (frameTerrain->visible && active == TOOL_DECOR)
		{
			const char* hints[5] = {lang::tr("lang_editor_leftFloorPlateOrWall"), lang::tr("lang_editor_rightFloorDecalOrWall"), lang::tr("lang_editor_shiftLeftWallTopProp"),
									lang::tr("lang_editor_ctrlLeftWallSpray"), lang::tr("lang_editor_shiftRightBackToAutomatic")};
			for (int i = 0; i < 5; ++i)
				k::text(hints[i], x + 29 * R, y + (770.f + (float)i * 34) * R, 24 * R, k::BODY, k::DIM);
		}
		if (frameSize->visible)
		{
			k::text(lang::tr("lang_editor_mapLook"), x + 29 * R, y + 230 * R, 22 * R);
			k::text(lang::tr("lang_editor_mapSize"), x + 29 * R, y + 330 * R, 22 * R);
			k::text(lang::format(lang::tr("lang_editor_sizeTiles"), {{"width", std::to_string(map->size[0])}, {"height", std::to_string(map->size[1])}}).c_str(), x + 29 * R, y + 356 * R, 25 * R);
		}
		return;
	}
	if (control == frameFile)
	{
		if (frameFile->visible)
			k::plate(x, y, w, h, k::RAISED);
		return;
	}
	CControl* files[4] = {btn_new, btn_open, btn_save, btn_saveAs};
	for (int i = 0; i < 4; ++i)
		if (control == files[i])
		{
			k::optionRow(x, y, w, h, hot ? k::HOVER : k::NORMAL);
			k::text(lang::tr(FILE_ROWS[i]), x + 12 * R, y + 6 * R, 24 * R, k::BODY, i == 2 && !isDirty ? k::DIM : k::INK);
			return;
		}
	if (control == btn_theme)
	{
		k::field(lang::tr(bv2::LOOK_LABELS[bv2::themeLook(map->theme)]), x, y, w, h, hot ? k::HOVER : k::NORMAL, k::FIELD_CYCLE);
		return;
	}
	for (const ToolRow& row : TOOL_ROWS)
		if (control == this->*row.button)
		{
			const bool current = active == row.tool;
			k::optionRow(x, y, w, h, current ? k::ACTIVE : hot ? k::HOVER
															   : k::NORMAL);
			const k::Colour& mark = row.colour == 1 ? k::BLUE : row.colour == 2 ? k::RED
															: current			? k::AMBER
																				: k::INK;
			k::glyph(row.mark, x + 13 * R, y + 13 * R, 27 * R, mark);
			k::text(lang::tr(row.label), x + 54 * R, y + 11 * R, 26 * R);
			if (*row.key)
				k::chip(row.key, x + w - 56 * R, y + 8 * R, 40 * R, 37 * R, k::NORMAL);
			return;
		}
}

void Editor2::Click(CControl* control)
{
	if (control == btn_file)
	{
		ShowFrame(frameFile->visible ? 0 : frameFile);
		return;
	}
	if (control == btn_terrain || control == btn_objects || control == btn_size)
	{
		ShowFrame(control == btn_terrain ? frameTerrain : control == btn_objects ? frameObjects
																				 : frameSize);
		return;
	}
	ShowFrame(0); // any other click closes the File menu
	if (control == btn_new)
	{
		activeDialog = new NewMapDialog(this, editorRoot->font, gameVar.cl_mapAuthorName);
		return;
	}
	if (control == btn_open)
	{
		activeDialog = new OpenMapDialog(this, editorRoot->font);
		return;
	}
	if (control == btn_save)
	{
		if (isDirty)
			SaveOrSaveAs();
		return;
	}
	if (control == btn_saveAs)
	{
		activeDialog = new SaveAsMapDialog(this, editorRoot->font, map->author_name, map->mapName);
		return;
	}
	if (control == btn_ground)
	{
		ActivateTool(0);
		return;
	}
	if (control == btn_alternative)
	{
		ActivateTool(1);
		return;
	}
	if (control == btn_block1)
	{
		ActivateTool(2);
		return;
	}
	if (control == btn_block2)
	{
		ActivateTool(3);
		return;
	}
	if (control == btn_block3)
	{
		ActivateTool(4);
		return;
	}
	if (control == btn_block4)
	{
		ActivateTool(5);
		return;
	}
	if (control == btn_block5)
	{
		ActivateTool(6);
		return;
	}
	if (control == btn_decor)
	{
		ActivateTool(TOOL_DECOR);
		return;
	}
	if (control == btn_redFlag)
	{
		ActivateTool(7);
		return;
	}
	if (control == btn_blueFlag)
	{
		ActivateTool(8);
		return;
	}
	if (control == btn_bombSite1)
	{
		ActivateTool(9);
		return;
	}
	if (control == btn_bombSite2)
	{
		ActivateTool(10);
		return;
	}
	if (control == btn_spawn)
	{
		ActivateTool(11);
		return;
	}
	if (control == btn_redSpawn)
	{
		ActivateTool(12);
		return;
	}
	if (control == btn_blueSpawn)
	{
		ActivateTool(13);
		return;
	}
	if (control == btn_insertLineH)
	{
		ActivateTool(14);
		return;
	}
	if (control == btn_insertLineV)
	{
		ActivateTool(15);
		return;
	}
	if (control == btn_removeLineH)
	{
		ActivateTool(16);
		return;
	}
	if (control == btn_removeLineV)
	{
		ActivateTool(17);
		return;
	}
	if (control == btn_theme)
	{
		// ROBO-259: cycle the four map looks; an old map's alias id moves on to the next look
		const bv2::MapLook look = bv2::nextLook(bv2::themeLook(map->theme));
		map->theme = bv2::LOOK_THEME_IDS[look];
		console->add(CString("\x3> Map theme: %s", lang::tr(bv2::LOOK_LABELS[look])));
		map->reloadTheme();
		map->reloadWeather();
		isDirty = true;
		return;
	}
	if (control == btn_clearMap)
	{
		map->theme = THEME_START;
		map->weather = WEATHER_NONE;
		map->dm_spawns.clear();
		map->blue_spawns.clear();
		map->red_spawns.clear();
		map->flagPodPos[0].set(0.0f, 0.0f, 0.0f);
		map->flagPodPos[1].set(0.0f, 0.0f, 0.0f);
		map->objective[0].set(0.0f, 0.0f, 0.0f);
		map->objective[1].set(0.0f, 0.0f, 0.0f);
		map->decorOverrides.cells.clear();
		for(int j = 0; j < map->size[1]; ++j)
		{
			for(int i = 0; i < map->size[0]; ++i)
			{
				int index = (j * map->size[0]) + i;
				if((i == 0) || (i == (map->size[0] - 1)) || (j == 0) || (j == (map->size[1] - 1)))
				{
					map->cells[index].passable = false;
					map->cells[index].height = 3;
				}
				else
				{
					map->cells[index].passable = true;
					map->cells[index].height = 0;
				}
				map->cells[index].splater[0] = 0.0f;
				map->cells[index].splater[1] = 0.0f;
				map->cells[index].splater[2] = 0.0f;
				map->cells[index].splater[3] = 0.0f;
			}
		}
		map->regenTex();
		map->reloadTheme();
		map->reloadWeather();
		isDirty = true;
		return;
	}
	if (control == btn_quit)
	{
		if (!isDirty)
		{
			needToShutDown = true;
			ShowFrame(0);
		}
		else
		{
			activeDialog = new SaveDirtyDialog(this, editorRoot->font, true);
		}
		return;
	}
}

#endif

