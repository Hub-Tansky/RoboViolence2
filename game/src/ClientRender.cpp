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

#include "ViewGeometry.h"
#include "UiGrid.h"
#ifndef CONSOLE
#include "Client.h"
#include "KeyManager.h"
#	include "ReportScreen.h"
#	include "Console.h"
#	include "CControl.h"
#	include "CMenuManager.h"

#	ifdef RENDER_LAYER_TOGGLE
	extern int renderToggle;
#endif

//
// Pour l'afficher
//
void Client::render(float & alphaScope)
{
  int i;
	CVector2i res = dkwGetResolution();

	if (game->thisPlayer)
	{
		if (game->thisPlayer->status == PLAYER_STATUS_ALIVE)
		{
			if (game->map)
			{
				game->map->camLookAt = (
					game->thisPlayer->currentCF.position*5 + 
					game->thisPlayer->currentCF.mousePosOnMap*4) / 9.0f;
				if (game->map->camLookAt[0] < 0) game->map->camLookAt[0] = 0;
				if (game->map->camLookAt[1] < -1) game->map->camLookAt[1] = -1;
				if (game->map->camLookAt[0] > (float)game->map->size[0]) game->map->camLookAt[0] = (float)game->map->size[0];
				if (game->map->camLookAt[1] > (float)game->map->size[1]+1) game->map->camLookAt[1] = (float)game->map->size[1]+1;
			}
		}
	}

	// C'est côté client qu'on fait ça ;)
	if (isConnected) game->render();

	// LE SNIPER SCOPE
	// HUD on the grid (ROBO-305): the 800 wide layout centred, gridL..gridR the whole grid in its units
	const float gridL = -ui::shift(ui::ANCHOR_CENTRE), gridR = ui::gridWidth() + gridL;
	int xM = ui::cursorX() + (int)gridL;
	int yM = ui::cursorY();
	ui::pushOrtho(ui::ANCHOR_CENTRE);
	glPushAttrib((GLbitfield)GL_ENABLE_BIT | (GLbitfield)GL_CURRENT_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	//--- Sniper scope!!
	if (game->thisPlayer && game->thisPlayer->status == PLAYER_STATUS_ALIVE)
	{
		if (game->thisPlayer->weapon && game->thisPlayer->weapon->weaponID == WEAPON_SNIPER)
		{
			if (game->map && game->map->camPos[2] > 8)
			{
				alphaScope = 10 - (game->map->camPos[2] - 2);
				alphaScope = (alphaScope > 0) ? 1 - (alphaScope / 2) : 1;
				glColor4f(0, 0, 0, alphaScope);
				if (!(menuManager.root && menuManager.root->visible) && !showMenu)
				{
					// render the scope view
					renderTexturedQuad(xM - 128, yM - 128, 256, 256, gameVar.tex_sniperScope);
					renderTexturedQuad((int)gridL, 0, (int)(gridR - gridL), yM - 128, 0);
					renderTexturedQuad((int)gridL, yM + 128, (int)(gridR - gridL), 600 - (yM + 128), 0);
					renderTexturedQuad((int)gridL, yM - 128, (int)((float)(xM - 128) - gridL), 256, 0);
					renderTexturedQuad(xM + 128, yM - 128, (int)(gridR - (float)(xM + 128)), 256, 0);
				}
				else
				{
					// render black background in the menu
					renderTexturedQuad((int)gridL, 0, (int)(gridR - gridL), 600, 0);
				}
			}
		}
	}

		glPopAttrib();
		ui::popOrtho();

		// Si on doit spawner on marque dans combient de temps
		if (game->thisPlayer)
		{
			ui::pushOrtho(ui::ANCHOR_CENTRE);
			glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
				glEnable(GL_TEXTURE_2D);
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				// Si on c faite tirer dessus
				if (game->thisPlayer->screenHit > 0)
				{
					glColor4f(1,1,1,game->thisPlayer->screenHit*3);
					glEnable(GL_TEXTURE_2D);
					glBindTexture(GL_TEXTURE_2D, tex_screenHit);
					draw::begin(draw::QUADS);
					draw::texCoord(0, 1);
					draw::vertex(gridL, 0);
					draw::texCoord(0, 0);
					draw::vertex(gridL, 600);
					draw::texCoord(1, 0);
					draw::vertex(gridR, 600);
					draw::texCoord(1, 1);
					draw::vertex(gridR, 0);
					draw::end();
				}


			glPopAttrib();
			ui::popOrtho();

			if (gameVar.r_showLatency && !showMenu) // the report and rules actions take that corner (ROBO-150)
			{
				dkglPushOrtho((float)res[0], (float)res[1]);
				glPushAttrib(GL_LINE_BIT | GL_ENABLE_BIT | GL_CURRENT_BIT);
					glEnable(GL_BLEND);
					float left = res[0] - (float)(PING_LOG_SIZE) - 15;
					float bottom = 65;
					float height = 40;
					float scaledHeight = height / 1000.0f;
					glDisable(GL_TEXTURE_2D);
					draw::begin(draw::QUADS);
					draw::color(0.7f, 0.7f, 0.7f, 0.4f);
					draw::vertex(left, bottom - height);
					draw::vertex(left, bottom);
					draw::vertex(left + PING_LOG_SIZE, bottom);
					draw::vertex(left + PING_LOG_SIZE, bottom - height);
					draw::end();

					glLineWidth(1.0f);
					draw::begin(draw::LINES);

					draw::color(1.0f, 0.0f, 0.0f, 0.6f);
					draw::vertex(left - 1, bottom, 0.0f);
					draw::vertex(left - 1, bottom - height, 0.0f);

					draw::color(1.0f, 1.0f, 0.0f, 0.6f);
					draw::vertex(left - 1, bottom, 0.0f);
					draw::vertex(left - 1, bottom - 200 * scaledHeight, 0.0f);

					draw::color(0.0f, 1.0f, 0.0f, 0.6f);
					draw::vertex(left - 1, bottom, 0.0f);
					draw::vertex(left - 1, bottom - 100 * scaledHeight, 0.0f);

					int j = game->thisPlayer->pingLogID;//, k = 0;
					int ping;
					for (int i = 0; i < PING_LOG_SIZE; i++, j++)//, k += 2)
					{
						if (j >= PING_LOG_SIZE)
							j = 0;
						ping = game->thisPlayer->pingLog[j]*33;
						if (ping > 1000 || ping < 0)
							ping = 1000;
						if (ping <= 100)
							draw::color(0.0f, 1.0f, 0.0f, 0.5f);
						else if (ping <= 200)
							draw::color(1.0f, 1.0f, 0.0f, 0.5f);
						else
							draw::color(1.0f, 0.0f, 0.0f, 0.5f);
						draw::vertex(left + i, bottom, 0.0f);
						draw::vertex(left + i, bottom - 1 - ping * scaledHeight, 0.0f);
					}
					draw::end();
					glPopAttrib();
					dkglPopOrtho();
			}

			// Scores, health, counters, chat and the event feed (ROBO-262, ClientHud.cpp)
			renderHud();

			// Les stats
			if (game->showStats && !reportScreen->isOpen()) // Tab moves the focus there (ROBO-150)
			{
				game->renderStats();

				if (blink < .25f)
				{
					ui::pushOrtho(ui::ANCHOR_CENTRE);
					glPushAttrib((GLbitfield)GL_ENABLE_BIT | (GLbitfield)GL_CURRENT_BIT);
					glEnable(GL_BLEND);
					glColor3f(1, 1, 1);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					switch (game->roundState)
					{
						default:
						case GAME_PLAYING:
							break;
						case GAME_BLUE_WIN:
							printCenterText(475, 5, 64, gameVar.lang_blueTeamWin);
							break;
						case GAME_RED_WIN:
							printCenterText(475, 5, 64, gameVar.lang_redTeamWin);
							break;
						case GAME_DRAW:
							printCenterText(475, 5, 64, gameVar.lang_roundDraw);
							break;
						case GAME_MAP_CHANGE:
							printCenterText(475, 5, 64, gameVar.lang_changingMap);
							break;
					}
					glPopAttrib();
					ui::popOrtho();
			}
			}
		}

	// On render le menu si c'est le cas
	if (showMenu && isConnected)
	{
		dkwClipMouse( false );
		menuManager.render(clientRoot);
		reportScreen->render();
	}
	else
	{
		if ((menuManager.root) && (menuManager.root->visible))
		{
			dkwClipMouse( false );
		}
		else
		{
			dkwClipMouse( true );
		}
	}

	// Finalement, par dessus tout, le crosshair
//	CVector2i cursor = dkwGetCursorPos_main();
//	int xM = (int)(((float)cursor[0]/(float)res[0])*800.0f);
//	int yM = (int)(((float)cursor[1]/(float)res[1])*600.0f);
	ui::pushOrtho(ui::ANCHOR_CENTRE);
	glPushAttrib((GLbitfield)GL_ENABLE_BIT | (GLbitfield)GL_CURRENT_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(1, .2f, .2f, hitIndicator);
	renderTexturedQuad(xM - 16, yM - 16, 32, 32, tex_crossHit);
	glPopAttrib();
	ui::popOrtho();

	// On se connecte
	if (!isConnected)
	{
		ui::pushOrtho(ui::ANCHOR_CENTRE);
		glPushAttrib((GLbitfield)GL_ENABLE_BIT | (GLbitfield)GL_CURRENT_BIT);
		glEnable(GL_BLEND);
		glColor3f(1, 1, 1);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		if (blink > .25f)
			printCenterText(400, 300 - 32, 64, gameVar.lang_connectingC);
		printCenterText(400, 332, 48, gameVar.lang_pressF10ToCancel);
		if (dkiGetState(DIK_F10) == DKI_DOWN)
			console->sendCommand("disconnect");
		glPopAttrib();
		ui::popOrtho();
	}
}

#endif

