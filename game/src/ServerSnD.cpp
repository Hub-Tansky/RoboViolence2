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

#include "Server.h"
#include "Console.h"



void Server::updateSnD(float delay)
{
	// Every minute, new spawn-slots and respawn everyone
	if (game->roundTimeLeft != 0)
		return;
	game->roundTimeLeft = gameVar.sv_roundTimeLimit;

	for (int i = 0; i < MAX_PLAYER; ++i)
		if (game->players[i])
			game->players[i]->spawnSlot = -1;

	for (int i = 0; i < MAX_PLAYER; ++i)
	{
		const Player* player = game->players[i];
		if (!player || (player->teamID != PLAYER_TEAM_BLUE && player->teamID != PLAYER_TEAM_RED))
			continue;
		net_svcl_player_hit playerHit = {};
		playerHit.damage = -100;
		playerHit.playerID = player->playerID;
		playerHit.fromID = (char)player->playerID;
		playerHit.weaponID = 0;
		playerHit.vel[0] = 0;
		playerHit.vel[1] = 0;
		playerHit.vel[2] = 1;
		bb_serverSend((char*)&playerHit, sizeof(net_svcl_player_hit), NET_SVCL_PLAYER_HIT, 0);
	}
}

