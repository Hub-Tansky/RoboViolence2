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
#include "Game.h"
#	include "Lang.h"
#	include "MapThemes.h"
#	include "Console.h"
#	include "Scene.h"
#	include "ViewGeometry.h"
#	include "UiGrid.h"
#	include "UiKit.h"
#	include <algorithm>

extern Scene * scene;

namespace
{
	// The vote box text (ROBO-021): key is lang_hud_voteCast or lang_hud_voteCastKeys
	CString voteText(const char* key, const Game::SVoting& voting)
	{
		return CString("%s", lang::format(lang::tr(key), {{"player", voting.votingFrom.s}, {"vote", voting.votingWhat.s}, {"yes", std::to_string(voting.votingResults[0])}, {"no", std::to_string(voting.votingResults[1])}}).c_str());
	}
}

#	ifdef RENDER_LAYER_TOGGLE
extern int renderToggle;
#	endif

//
// Render
//
void Game::render()
{
	int i;
	dkoDisable(DKO_MULTIPASS);
//	dkoEnable(DKO_RENDER_NODE);
//	dkoEnable(DKO_RENDER_FACE);

	// On render la map
	if (map) 
	{
		if (map->fogDensity > 0 && gameVar.r_weatherEffects)
		{
			glEnable(GL_FOG);
			glFogi(GL_FOG_MODE, GL_LINEAR);
			glFogfv(GL_FOG_COLOR, map->fogColor.s);
			glFogf(GL_FOG_DENSITY, map->fogDensity);
			glFogf(GL_FOG_START, map->camPos[2] - map->fogStart);
			glFogf(GL_FOG_END, map->camPos[2] - map->fogEnd);
		}
		else
		{
			glDisable(GL_FOG);
		}

		// Positionne la camera
		glLoadIdentity();
		CVector3f up(0,1,1);
		normalize(up);
		for (i=0;i<1;++i)
		{
			if (thisPlayer)
			{
				if (thisPlayer->status == PLAYER_STATUS_ALIVE)
				{
					if (thisPlayer->scopeMode == true)
					{
						dkglSetProjection(80, .1f, 50, view::aspect(view::current()), 1);
						gluLookAt(
							thisPlayer->currentCF.position[0], 
							thisPlayer->currentCF.position[1], 
							.4f, 
							thisPlayer->currentCF.mousePosOnMap[0], 
							thisPlayer->currentCF.mousePosOnMap[1], .4f, 
							0, 0, 1);
						break;
					}
				}
			}
			if (map->introAnim < map->introAnimLenght && map->dko_cam)
			{
				dkglSetProjection(50, .1f, 1000, view::aspect(view::current()), 1);
				CVector3f camPos;
				CVector3f camTarget;
				dkoGetDummyPosition("dum_cam", map->dko_cam, camPos.s, (short)map->introAnim);
				dkoGetDummyPosition("dum_target", map->dko_cam, camTarget.s, (short)map->introAnim);
				camPos *= .1f;
				camTarget *= .1f;
					gluLookAt(
						camPos[0], camPos[1], camPos[2], 
						camTarget[0], camTarget[1], camTarget[2], 
						0, 0, 1);
			}
			else
			{
				if (gameVar.sv_topView)
				{
					if (thisPlayer)
					{
						gluLookAt(
							map->camPos[0]/* + thisPlayer->shootShakeDis[0] * .25f*/, map->camPos[1]/* + thisPlayer->shootShakeDis[1] * .25f*/, map->camPos[2]/* + thisPlayer->shootShakeDis[2] * .25f*/, 
							map->camPos[0]/* + thisPlayer->shootShakeDis[0] * .25f*/, map->camPos[1]/* + thisPlayer->shootShakeDis[1] * .25f*/, 0/* + thisPlayer->shootShakeDis[2] * .25f*/, 
							up[0], up[1], up[2]);
					}
					else
					{
						gluLookAt(
							map->camPos[0], map->camPos[1], map->camPos[2], 
							map->camPos[0], map->camPos[1], 0, 
							up[0], up[1], up[2]);
					}
				}
				else
				{
					gluLookAt(
						map->camPos[0], map->camPos[1]-4.0f, map->camPos[2], 
						map->camPos[0], map->camPos[1]-1.0f, 0, 
						up[0], up[1], up[2]);
				}
			}
		}

	#ifdef RENDER_LAYER_TOGGLE
		if (renderToggle >= 0)
	#endif
			if (gameVar.r_reflection && (map->weather == WEATHER_RAIN || bv2::themeLook(map->theme) == bv2::LOOK_WINTER_COMING))
			{
				glPushMatrix();
				glScalef(1,1,-1);
				glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LIGHTING_BIT);

					// Le soleil
				//	glEnable(GL_LIGHTING);
				//	dkglSetPointLight(1, -1000, 1000, 2000, 1, 1, 1);

					//--- Full 3D map wow
					if (map->dko_map)
					{
						glPushAttrib(GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_ENABLE_BIT);
							glCullFace(GL_FRONT);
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

									glEnable(GL_LIGHTING);
									dkglSetPointLight(1, -1000, 1000, 2000, 1, 1, 1);

									// On render les trucs genre flag pod, flag, canon
									map->renderMisc();

									// On render les players
									for (i=0;i<MAX_PLAYER;++i) if (players[i]) players[i]->render();

									// On render les rockets, grenades et autres projectiles
									ZEVEN_VECTOR_CALL(projectiles, i, render());

									// On render les projectiles client (Gibs et autre shit visuel)
									ZEVEN_VECTOR_CALL(clientProjectiles, i, render());

									// On render les douilles
									ZEVEN_VECTOR_CALL(douilles, i, render());

								glPopMatrix();
						//	glCullFace(GL_BACK);
						glPopAttrib();
					}
					else
					{
						//--- Sky
						glColor3fv(map->fogColor.s);
						dkglPushOrtho(10,10);
							renderTexturedQuad(0,0,10,10,gameVar.tex_sky);
						dkglPopOrtho();

						glCullFace(GL_FRONT);
						glEnable(GL_LIGHTING);
						dkglSetPointLight(1, -1000, 1000, 2000, 1, 1, 1);

						// On render les trucs genre flag pod, flag, canon
						map->renderMisc();

						// On render les players
						for (i=0;i<MAX_PLAYER;++i) if (players[i]) players[i]->render();

						// On render les rockets, grenades et autres projectiles
						ZEVEN_VECTOR_CALL(projectiles, i, render());

						// On render les projectiles client (Gibs et autre shit visuel)
						ZEVEN_VECTOR_CALL(clientProjectiles, i, render());

						// On render les douilles
						ZEVEN_VECTOR_CALL(douilles, i, render());

						// On render les murs
						map->renderWalls();
					}

				glPopAttrib();

				// Les trails
				glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
					glDepthMask(GL_FALSE);
						glEnable(GL_BLEND);
					//	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					//	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
						glEnable(GL_TEXTURE_2D);
					//	ZEVEN_VECTOR_CALL(trails, i, render());
						for (i=0;i<(int)trails.size();++i)
						{
							if (trails[i]->trailType == 0)
							{
								glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
								glBindTexture(GL_TEXTURE_2D, gameVar.tex_smokeTrail);
							}
							else if (trails[i]->trailType == 1)
							{
								glBlendFunc(GL_SRC_ALPHA, GL_ONE);
								glBindTexture(GL_TEXTURE_2D, gameVar.tex_glowTrail);
							}
							trails[i]->render();
						}
				//		ZEVEN_VECTOR_CALL(trails, i, renderBullet());
						for (i=0;i<(int)trails.size();++i)
						{
							if (trails[i]->trailType != 0) continue;
							glBlendFunc(GL_SRC_ALPHA, GL_ONE);
							glBindTexture(GL_TEXTURE_2D, gameVar.tex_shotGlow);
							trails[i]->renderBullet();
						}
					glDepthMask(GL_TRUE);
				glPopAttrib();

				// Les particules
				glPushAttrib(GL_ENABLE_BIT);
					glDisable(GL_FOG);
					if (gameVar.r_particleLighting)
					{
						glEnable(GL_LIGHTING);
						dkglSetPointLight(1, -2000, 2000, 1000, 1, 1, 1);
					}
					dkpSetSorting(gameVar.r_particleSort);
					dkpRender();
				glPopAttrib();
				glCullFace(GL_BACK);
			glPopMatrix();

			glClear(GL_DEPTH_BUFFER_BIT);
			}

	//	glEnable(GL_LIGHTING);

		glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LIGHTING_BIT);
			// On trouve la position de la souri
			if (thisPlayer && !console->isActive())
			{
				if (thisPlayer->status == PLAYER_STATUS_ALIVE && !showMenu && !thisPlayer->scopeMode)
				{
					CVector2i res = dkwGetResolution();
					CVector2i mousePos = dkwGetCursorPos_main();

					// The cursor spans the window; the 3D view may be the 4:3 part between the bars
					view::Rect v = view::current();
					mousePos[0] = static_cast<int>(mousePos[0] * (float)v.w / res[0] + (res[0] - v.w) / 2.0f);

					mousePos[1] = res[1] - mousePos[1];
					CVector3f nearMouse = dkglUnProject(mousePos, 0.0f);
					CVector3f farMouse = dkglUnProject(mousePos, 1.0f);
					float percent = nearMouse[2] / (nearMouse[2] - farMouse[2]);
				//	if (!(thisPlayer->weapon->weaponID == WEAPON_PHOTON_RIFLE && dkiGetState(gameVar.k_shoot)))
				//	{
						thisPlayer->currentCF.mousePosOnMap = nearMouse + (farMouse - nearMouse) * percent;
				//	}
				}
			}

			// Le soleil
			glEnable(GL_LIGHTING);
			dkglSetPointLight(1, -1000, 1000, 2000, 1, 1, 1);

			//--- Do we have water drip?
			#ifdef RENDER_LAYER_TOGGLE
				if (renderToggle >= 1)
			#endif
			if (gameVar.r_showGroundMark)
			{
				glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
					glDepthMask(GL_FALSE);
					glDisable(GL_LIGHTING);
					glEnable(GL_TEXTURE_2D);
					glEnable(GL_BLEND);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glBindTexture(GL_TEXTURE_2D, gameVar.tex_drip);
						for (int i=0;i<MAX_FLOOR_MARK;++i) if (drips[i].life > 0) drips[i].render();
				glPopAttrib();
			}

			// Render la map
			map->renderGround();

			//--- Full 3D map wow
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

			// On render les floor mark et projectile shadows
			glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
				glDepthMask(GL_FALSE);
				glDisable(GL_LIGHTING);
				glEnable(GL_TEXTURE_2D);
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				// Les marke de bomb ou de sang
				#ifdef RENDER_LAYER_TOGGLE
					if (renderToggle >= 5)
				#endif
				if (gameVar.r_showGroundMark)
				{
					for (int i=0;i<MAX_FLOOR_MARK;++i) if (floorMarks[i].delay > 0) floorMarks[i].render();
				}

				// Lui on a pas le choix de l'afficher vu que ça fait parti du gameplay

				// On render les shadows des projectiles
				if (gameVar.r_projectileShadow)
				{
					glBindTexture(GL_TEXTURE_2D, tex_baboShadow);
					glEnable(GL_TEXTURE_2D);
					glColor4f(0,0,0,.35f);
					// On render les rockets, grenades et autres projectiles
					ZEVEN_VECTOR_CALL(projectiles, i, renderShadow());
				}

				// On render les shadows des projectiles client
				if (gameVar.r_projectileShadow)
				{
					glBindTexture(GL_TEXTURE_2D, tex_baboShadow);
					glEnable(GL_TEXTURE_2D);
					glColor4f(0,0,0,.35f);
					// On render les rockets, grenades et autres projectiles
					ZEVEN_VECTOR_CALL(clientProjectiles, i, renderShadow());
				}
			glPopAttrib();

			// On render les trucs genre flag pod, flag, canon
			#ifdef RENDER_LAYER_TOGGLE
				if (renderToggle >= 6)
			#endif
			map->renderMisc();

			// On render les players
			#ifdef RENDER_LAYER_TOGGLE
				if (renderToggle >= 6)
			#endif
			for (i=0;i<MAX_PLAYER;++i) if (players[i]) players[i]->render();

			// On render les rockets, grenades et autres projectiles
			#ifdef RENDER_LAYER_TOGGLE
				if (renderToggle >= 7){
			#endif
			ZEVEN_VECTOR_CALL(projectiles, i, render());

			// On render les projectiles clients
			ZEVEN_VECTOR_CALL(clientProjectiles, i, render());
			#ifdef RENDER_LAYER_TOGGLE
				}
			#endif

			// On render les douilles
			#ifdef RENDER_LAYER_TOGGLE
				if (renderToggle >= 9)
			#endif
			ZEVEN_VECTOR_CALL(douilles, i, render());

			if (!map->dko_map)
			{
				// On render les shadows
				#ifdef RENDER_LAYER_TOGGLE
					if (renderToggle >= 10)
				#endif
				map->renderShadow();

				// On render les murs
				#ifdef RENDER_LAYER_TOGGLE
					if (renderToggle >= 11)
				#endif
				map->renderWalls();
			}
		glPopAttrib();

		// Les trails
		glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
			glDepthMask(GL_FALSE);
				glEnable(GL_BLEND);
			//	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			//	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
				glEnable(GL_TEXTURE_2D);
			//	ZEVEN_VECTOR_CALL(trails, i, render());
				#ifdef RENDER_LAYER_TOGGLE
					if (renderToggle >= 12)
				#endif
				for (i=0;i<(int)trails.size();++i)
				{
					if (trails[i]->trailType == 0)
					{
						glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
						glBindTexture(GL_TEXTURE_2D, gameVar.tex_smokeTrail);
					}
					else if (trails[i]->trailType == 1)
					{
						glBlendFunc(GL_SRC_ALPHA, GL_ONE);
						glBindTexture(GL_TEXTURE_2D, gameVar.tex_glowTrail);
					}
					trails[i]->render();
				}
		//		ZEVEN_VECTOR_CALL(trails, i, renderBullet());
				#ifdef RENDER_LAYER_TOGGLE
					if (renderToggle >= 13)
				#endif
				for (i=0;i<(int)trails.size();++i)
				{
					if (trails[i]->trailType != 0) continue;
					glBlendFunc(GL_SRC_ALPHA, GL_ONE);
					glBindTexture(GL_TEXTURE_2D, gameVar.tex_shotGlow);
					trails[i]->renderBullet();
				}
			glDepthMask(GL_TRUE);
		glPopAttrib();

		// Sniper aiming point
	/*	for (i=0;i<MAX_PLAYER;++i) 
		{
			if (players[i]) 
			{
				if (players[i]->status == PLAYER_STATUS_ALIVE && 
					players[i]->weapon->weaponID == WEAPON_SNIPER &&
					players[i] != thisPlayer)
				{
					glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
						glDepthMask(GL_FALSE);
						glDisable(GL_LIGHTING);
						glEnable(GL_TEXTURE_2D);
						glDisable(GL_DEPTH_TEST);
						glDisable(GL_FOG);
						glBindTexture(GL_TEXTURE_2D, gameVar.tex_shotGlow);
						glEnable(GL_BLEND);
						glBlendFunc(GL_SRC_ALPHA, GL_ONE);
						glPushMatrix();
							glTranslatef(players[i]->currentCF.mousePosOnMap[0], players[i]->currentCF.mousePosOnMap[1], 0);
							glScalef(.10f, .10f, .10f);
							if (players[i]->teamID == PLAYER_TEAM_RED)
							{
								glColor4f(1, .5f, .5f, cosf(dotAnim * TO_RADIANT) * .5f + .5f);
							}
							else
							{
								glColor4f(.5f, .5f, 1, sinf(dotAnim * TO_RADIANT) * .5f + .5f);
							}
							glBegin(GL_QUADS);
								glTexCoord2i(0,1);
								glVertex2i(-1,1);
								glTexCoord2i(0,0);
								glVertex2i(-1,-1);
								glTexCoord2i(1,0);
								glVertex2i(1,-1);
								glTexCoord2i(1,1);
								glVertex2i(1,1);
							glEnd();
						glPopMatrix();
						glPushMatrix();
							glTranslatef(players[i]->currentCF.mousePosOnMap[0], players[i]->currentCF.mousePosOnMap[1], 0);
							glScalef(.20f, .20f, .20f);
							if (players[i]->teamID == PLAYER_TEAM_RED)
							{
								glColor4f(1, .5f, .5f, cosf(dotAnim * TO_RADIANT) * -.5f + .5f);
							}
							else
							{
								glColor4f(.5f, .5f, 1, sinf(dotAnim * TO_RADIANT) * -.5f + .5f);
							}
							glBegin(GL_QUADS);
								glTexCoord2i(0,1);
								glVertex2i(-1,1);
								glTexCoord2i(0,0);
								glVertex2i(-1,-1);
								glTexCoord2i(1,0);
								glVertex2i(1,-1);
								glTexCoord2i(1,1);
								glVertex2i(1,1);
							glEnd();
						glPopMatrix();
					glPopAttrib();
				}
			}
		}*/
		// Les particules
		glPushAttrib(GL_ENABLE_BIT);
			glDisable(GL_FOG);
			if (gameVar.r_particleLighting)
			{
				glEnable(GL_LIGHTING);
				dkglSetPointLight(1, -2000, 2000, 1000, 1, 1, 1);
			}
			dkpSetSorting(gameVar.r_particleSort);
			#ifdef RENDER_LAYER_TOGGLE
				if (renderToggle >= 14)
			#endif
			dkpRender();
		glPopAttrib();

		//--- Le weather
			#ifdef RENDER_LAYER_TOGGLE
				if (renderToggle >= 15)
			#endif
		if (map->m_weather) map->m_weather->render();

		//--- Nuke flash!!!!!!
		glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
			glDepthMask(GL_FALSE);
			glDisable(GL_LIGHTING);
			glEnable(GL_TEXTURE_2D);
			glDisable(GL_DEPTH_TEST);
			glDisable(GL_FOG);
			glBindTexture(GL_TEXTURE_2D, gameVar.tex_shotGlow);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			for (i=0;i<(int)nikeFlashes.size();++i)
			{
				nikeFlashes[i]->render();
			}
		glPopAttrib();

		// Le hit point
	/*	glPushAttrib(GL_CURRENT_BIT);
			glColor3f(1,0,0);
			glBegin(GL_LINES);
				glVertex3fv((gameVar.ro_hitPoint + CVector3f(-1,0,0)).s);
				glVertex3fv((gameVar.ro_hitPoint + CVector3f(1,0,0)).s);
				glVertex3fv((gameVar.ro_hitPoint + CVector3f(0,-1,0)).s);
				glVertex3fv((gameVar.ro_hitPoint + CVector3f(0,1,0)).s);
				glVertex3fv((gameVar.ro_hitPoint + CVector3f(0,0,-1)).s);
				glVertex3fv((gameVar.ro_hitPoint + CVector3f(0,0,1)).s);
			glEnd();
		glPopAttrib();*/

		// La minimap
		#ifdef RENDER_LAYER_TOGGLE
			if (renderToggle >= 16)
		#endif
		renderMiniMap();

		view::Rect v = view::current();
		dkglPushOrtho((float)v.w, (float)v.h);
			glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
				glEnable(GL_TEXTURE_2D);
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				// On render le nom des players
				for (i=0;i<MAX_PLAYER;++i)
					if (players[i] && players[i] != thisPlayer)
						players[i]->renderName();

				// On va renderer le nb de projectile (temporaire)
			//	dkfBindFont(font);
			//	dkfPrint(50,0,100,0,CString("%i",(int)projectiles.size()).s);
			glPopAttrib();
		dkglPopOrtho();
	}

	//--- On render le voting
	if (voting.votingInProgress)
	{
		view::Rect v = view::current();
		dkglPushOrtho((float)v.w, (float)v.h);
			glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
				glEnable(GL_TEXTURE_2D);
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				//--- Render le vote à l'écran
				if (voting.votingInProgress)
				{
					if (scene->client->blink <= .25f)
						printRightText((float)v.w - 10, 10, 30, CString("%s", lang::format(lang::tr("lang_hud_voting"), {{"seconds", std::to_string((int)(voting.remaining))}}).c_str()));
					if (voting.voted)
					{
						//--- Draw the vote bla bla bla
						printRightText((float)v.w - 10, 40, 30, voteText("lang_hud_voteCast", voting));
					}
					else
					{
						//--- Draw the vote bla bla bla
						printRightText((float)v.w - 10, 40, 30, voteText("lang_hud_voteCastKeys", voting));
					}
				}
			glPopAttrib();
		dkglPopOrtho();
	}
}



//
// The minimap bottom-left (ROBO-262, round 7 match-and-editor.js minimap): filled walls on a 70% dark plate, team
// dots and enemy diamonds, flags as icons, the player as a white arrow. Who shows is as before ROBO-262.
void Game::renderMiniMap()
{
	namespace k = ui::kit;
	const float R = k::R, x = 55 * R, y = 832 * R, w = 249 * R, h = 193 * R;
	const float scalar = std::min((w - 8 * R) / (float)map->size[0], (h - 6 * R) / (float)map->size[1]);
	const float mw = (float)map->size[0] * scalar, mh = (float)map->size[1] * scalar;
	const float ox = x + (w - mw) / 2, oy = y + (h - mh) / 2;
	// map units to the grid; the map's y grows upward
	auto at = [&](const CVector3f& pos, float& px, float& py)
	{
		px = ox + pos[0] * scalar;
		py = oy + mh - pos[1] * scalar;
	};
	auto mark = [&](const char* glyph, const CVector3f& pos, float size, const k::Colour& c)
	{
		float px = 0, py = 0;
		at(pos, px, py);
		k::glyph(glyph, px - size / 2, py - size / 2, size, c);
	};

	ui::pushOrtho(ui::ANCHOR_LEFT);
	glPushAttrib((GLbitfield)GL_ENABLE_BIT | (GLbitfield)GL_CURRENT_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_CULL_FACE);
	k::flat(x, y, w, h, k::PANEL, .70f);

	// the walls are white on black in texMap: added in steel, the floor adds nothing
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, map->texMap);
	glBlendFunc(GL_ONE, GL_ONE);
	glColor3f(k::STEEL.r, k::STEEL.g, k::STEEL.b);
	glBegin(GL_QUADS);
	glTexCoord2f(0, 0);
	glVertex2f(ox, oy + mh);
	glTexCoord2f(0, map->texMapSize[1]);
	glVertex2f(ox, oy);
	glTexCoord2f(map->texMapSize[0], map->texMapSize[1]);
	glVertex2f(ox + mw, oy);
	glTexCoord2f(map->texMapSize[0], 0);
	glVertex2f(ox + mw, oy + mh);
	glEnd();
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	if (thisPlayer)
	{
		const bool teams = gameType != GAME_TYPE_SND && gameType != GAME_TYPE_DM;
		if (gameType == GAME_TYPE_CTF)
		{
			// the empty pods, then the flags
			for (int t = 0; t < 2; ++t)
				if (map->flagState[t] != -2)
				{
					float px = 0, py = 0;
					at(map->flagPodPos[t], px, py);
					k::flat(px - 3 * R, py - 3 * R, 6 * R, 6 * R, t == 0 ? k::BLUE : k::RED);
				}
			if (thisPlayer->teamID == PLAYER_TEAM_RED || (thisPlayer->teamID == PLAYER_TEAM_BLUE && map->flagState[0] < 0))
				mark("flag", map->flagPos[0], 24 * R, k::BLUE);
			if (thisPlayer->teamID == PLAYER_TEAM_BLUE || (thisPlayer->teamID == PLAYER_TEAM_RED && map->flagState[1] < 0))
				mark("flag", map->flagPos[1], 24 * R, k::RED);
		}
		for (int i = 0; i < MAX_PLAYER; ++i)
		{
			Player* p = players[i];
			if (!p || p == thisPlayer)
				continue;
			const k::Colour& team = !teams ? k::INK : p->teamID == PLAYER_TEAM_RED ? k::RED
																				   : k::BLUE;
			const bool ally = teams && (p->teamID == thisPlayer->teamID || thisPlayer->teamID == PLAYER_TEAM_SPECTATOR);
			if (ally && p->status == PLAYER_STATUS_ALIVE)
				mark("dot", p->currentCF.position, 16 * R, team);
			else if (!ally && thisPlayer->teamID != PLAYER_TEAM_SPECTATOR && (p->status == PLAYER_STATUS_ALIVE || p->firedShowDelay > 0) && p->firedShowDelay > 0)
				mark("diamond", p->currentCF.position, 18 * R, team); // enemies show while they fire
		}
		if (thisPlayer->status == PLAYER_STATUS_ALIVE)
		{
			float px = 0, py = 0;
			at(thisPlayer->currentCF.position, px, py);
			glPushMatrix();
			glTranslatef(px, py, 0);
			glRotatef(-thisPlayer->currentCF.angle, 0, 0, 1);
			k::glyph("player", -10.5f * R, -10.5f * R, 21 * R, k::INK);
			glPopMatrix();
		}
	}
	glPopAttrib();
	ui::popOrtho();
}
#endif

