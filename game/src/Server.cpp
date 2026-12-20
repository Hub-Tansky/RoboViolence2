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

#include "Paths.h"
#include "AssetRegistry.h"
#include "Server.h"
#include "Console.h"
#include "netPacket.h"
#include "CCurl.h"
#include "ReportGen.h"
#include "ServerText.h"
#include "Skins.h"
#include <time.h>
#include <fstream>
#include <algorithm>
#ifdef BV2_PLATFORM_WINDOWS
	#include <direct.h>
#else
	#include <dirent.h>
    #include <unistd.h>
#endif



//
// Constructeur
//
Server::Server(Game * pGame): maxTimeOverMaxPing(5.0f)//, maxIdleTime(180.0f)
{
	game = pGame;
	game->isServerGame = true;
#ifndef CONSOLE
	font = dkfCreateFont(bv2::assetPath("fonts/babo"));
#endif
	needToShutDown = false;
	pingDelay = 0;
	changeMapDelay = 0;
	frameID = 0;
	autoBalanceTimer = 0;
	infoSendDelay = 15;

	// reset cached users
	CachedIndex = 0; // what index are we going to use for next client
	for( int i = 0; i < 50; i++ )
	{
		CachedPlayers[i].Valid = false;
		CachedPlayers[i].NickName[0] = '\0';
		CachedPlayers[i].IP[0] = '\0';
	}

	// Load the bans without the expired ones; 0.0.1's binary banlist moves to banlist.tsv, dated today
	bans.load(bv2::userFile("banlist.tsv"), bv2::userFile("banlist"), (long long)time(nullptr), gameVar.sv_banDays);
	botNames = bots::loadNames(bv2::contentFile("main/bots/names.txt"));
	//reportUploadURLs.push_back("http://localhost/index.php");
}



#include "CMaster.h"
//
// Destructeur
//
Server::~Server()
{

	if (master) master->RunningServer = 0;

    mapList.clear();
#ifndef CONSOLE
	dkfDeleteFont(&font);
#endif

	bb_serverShutdown();
	ZEVEN_SAFE_DELETE(game);

	stKillServ killServ;
	killServ.Port = gameVar.sv_port;
	if (master) master->sendPacket((char*)(&killServ), sizeof(stKillServ), KILL_SERV);
}



//
// Le voting validity
//
bool Server::validateVote(CString vote)
{
	CString com = vote;
	CString command = com.getFirstToken(' ');
	CString var = com.getFirstToken(' ');

	// If setting a var, remove the 'set' since it is not included
	// in the list.
	if (strnicmp("set sv_", vote.s, 7) == 0)
		command = var;

	// Not case sensitive
	command.toLower();

	// Compare against allowed commands
	for (std::vector<CString>::iterator i = voteList.begin(); i != voteList.end(); ++i)
		if (*i == command)
			return true;

	return false;
}



//
// Pour starter le server
//
int Server::host()
{
	//permet de spawner un serveur
	if (bb_serverCreate(false, MAX_PLAYER, gameVar.sv_port)) 
	{
		isRunning = false;
		return 0;
	}
	else 
	{
		srand((unsigned int)time(0));
		game->mapSeed = rand()%1000000; // Quin, 1000000 maps, c tu assez �?
		game->createMap();
		nextMap = game->mapName;
		mapList.push_back(game->mapName);
		if(!game->map)
		{
			console->add("\x4> Map not loaded", true);
			needToShutDown = true;
			isRunning = false;
			return 0;
		}
		if(!IsMapValid(*game->map, game->gameType))
		{
			console->add("\x4> Map is missing some entities, server can not be started", true);
			needToShutDown = true;
			isRunning = false;
			return 0;
		}
		isRunning = true;

		// La game roule!
		// On ouvre notre port UDP
		if (bb_peerBindPort(gameVar.sv_port ) == 1)
		{
			console->add(CString("\x4> Error binding port on %i.", gameVar.sv_port/* + 1*/), true);
		}

		//"register" the server with our master server ( for udp broadcast ... kind of an hack )
		master->RunningServer = this;

		return 1;
	}
}



//
// Pour changer la map
//
void Server::changeMap(CString & mapName)
{
	if (isRunning)
	{
		if (game)
		{
			// if map name is not given - the next map the server already picked after the last map change, else the
			// rotation's pick (queryNextMap again would skip that map)
			mapName.trim(' ');
			if(mapName == "")
			{
				mapName = nextMap != "" && nextMap != game->mapName ? nextMap : queryNextMap();
			}
			//--- Check first is that map exist. Names match any case: map files are case-sensitive on Linux servers.
			std::string found = bv2::findMapName(mapName.s);
			if (found.empty())
			{
				console->add(CString("\x9> Warning, map not found %s", mapName.s), true);
				return;
			}
			mapName = found.c_str();
			console->add(CString("\x9> Changing map to %s", mapName.s), true);
			clearStatsCache();
			nextMap = mapName;
			changeMapDelay = 10;
			net_svcl_round_state roundState;
			game->roundState = GAME_MAP_CHANGE;
			roundState.newState = game->roundState;
			roundState.reInit = false;
			bb_serverSend((char*)&roundState, sizeof(net_svcl_round_state), NET_SVCL_GAME_STATE, 0);
		}
	}
}

void Server::addmap(CString & mapName)
{
	//--- Check first is that map exist.
	CString filename("%s", bv2::mapFileForRead(mapName.s).c_str());
	FILE* fic = fopen(filename.s, "rb");
	if (!fic)
	{
		console->add(CString("\x9> Warning, map not found %s", mapName.s), true);
		return;
	}
	else
	{
		fclose(fic);
	}

	// Un map ne peut pas �re l�2 fois (c poche mais c hot)
	for (int i=0;i<(int)mapList.size();++i)
	{
		if (mapList[i] == mapName) return;
	}
	mapList.push_back(mapName);

	console->add(CString("\x9> %s added", mapName.s), true);
}

void Server::removemap(CString & mapName)
{
	if (mapName == game->mapName) return;
	for (int i=0;i<(int)mapList.size();++i)
	{
		if (mapList[i] == mapName)
		{
			console->add(CString("\x9> %s removed", mapName.s), true);
			mapList.erase(mapList.begin()+i);
			for (int i=0;i<(int)mapInfoList.size();++i)
			{//removes from the info list
				if (mapInfoList[i].mapName == mapName)
				{
					mapInfoList.erase(mapInfoList.begin()+i);
					return;
				}
			}
			return;
		}
	}
}

std::vector<CString> Server::populateMapList(bool all)
{
	std::vector<CString> maps;
	if (all == false)
		maps = mapList;
	else
	{
		std::vector<std::string> names = bv2::listMapNames();
		for (size_t i = 0; i < names.size(); ++i)
			maps.push_back(CString("%s", names[i].c_str()));
	}
	return maps;
}



//
// Pour aller chercher la prochaine map �loader
//
CString Server::queryNextMap()
{
	CString currentName = game->mapName;
	int lengthDif = mapList.size() - mapInfoList.size();
	for(int i = (int)mapList.size() - lengthDif; i < (int)mapList.size(); i++)
	{//because generating the map info requires creating the map and we dont want to do this midgame with the addmap command for fear of bugs, this is kept separately in map list
		// R9: measure a separate map; replacing the game's map reloaded the running one mid-game
		Map map(mapList[i], game, 0);
		int mapArea = 0;
		if (map.isValid && map.cells)
			for (int j = 1; j < map.size[0] - 1; j++)
				for (int k = 1; k < map.size[1] - 1; k++)
				{//get the total area
					if(map.cells[k*map.size[0] + j].passable)
					{
						mapArea++;
					}
				}
		mapInfo mInfo = {mapList[i], mapArea, 1000000000};
		mapInfoList.push_back(mInfo);
	}
	if (mapInfoList.empty()) // R9: no rotation: keep the current map
		return currentName;
	int indexOfMax = -1;
	for (int i = 0; i < (int)mapInfoList.size(); ++i)
	{
		if (mapInfoList[i].mapName == currentName)
		{
			mapInfoList[i].lastPlayed = 1;
		}
		else
		{
			mapInfoList[i].lastPlayed++;
		}
		bool suitable = filterMapFromRotation(mapInfoList[i]);
		if (suitable)//Only select indices of suitable maps
		{
			if(indexOfMax == -1)
			{
				indexOfMax = i;
			}
			else if(mapInfoList[i].lastPlayed > mapInfoList[indexOfMax].lastPlayed)
			{
				indexOfMax = i;
			}
		}
	}
	if(indexOfMax >= 0)
	{
		CString infoOutput = mapInfoList[indexOfMax].mapName;
		infoOutput+= ": ";
		infoOutput+= mapInfoList[indexOfMax].mapArea;
		console->add(infoOutput, true, true);
		mapInfoList[indexOfMax].lastPlayed = 0;
		return mapInfoList[indexOfMax].mapName;
	}
	else
	{
		int n = (int)mapInfoList.size() - 1;
		int index = rand(0,n);
		mapInfoList[index].lastPlayed = 0;
		return mapInfoList[index].mapName;
	}
}



//
// Update de babonet
//
void Server::updateNet(float delay, bool send)
{
	// On update le server
	char IPDuGars[16];
	int clientID = bb_serverUpdate(delay, UPDATE_SEND_RECV, IPDuGars);//(send)?UPDATE_SEND:UPDATE_RECV);
	console->debugBBNET(false, true);
	int playerID = -1;
	if (clientID > 0)
	{
		// On a un nouveu client!
		console->add(CString("\x3> A client has connected. Client ID : %i", clientID), true);
		if (gameVar.c_netlog)
			console->add(CString("server> [net] new TCP client babonetID=%i IP=%s (expect GAMEVERSION_ACCEPTED then PLAYER_INFO)", clientID, IPDuGars), true);

		// Check against ban list
		if (const retention::Ban * ban = bans.match(IPDuGars, (long long)time(nullptr), gameVar.sv_banDays))
		{
			bb_serverDisconnectClient(clientID);
			console->add(CString("\x3> Disconnecting banned client, %s. IP: %s", ban->name.c_str(), ban->ip.c_str()), true);
			return;
		}

		// On le cr�A
		playerID = game->createNewPlayerSV(clientID);
		if (playerID == -1)
		{
			// Oups!! Y a pus de place, on le canne
			bb_serverDisconnectClient(clientID);
			console->add("\x3> Disconnecting client, server is full", true);
		}
		else
		{
			strcpy(game->players[playerID]->playerIP, IPDuGars);
			validator.join(*game->players[playerID]);

			// A fresh password challenge, then the game version
			net_svcl_join_challenge challenge;
			credentials::nonce(joinNonce[playerID]);
			adminFails[playerID] = 0;
			joinWait[playerID] = 0.0f;
			memcpy(challenge.nonce, joinNonce[playerID], sizeof(challenge.nonce));
			bb_serverSend((char*)&challenge, sizeof(net_svcl_join_challenge), NET_SVCL_JOIN_CHALLENGE, clientID);
			net_svcl_gameversion gameVersion;
			gameVersion.gameVersion = GAME_VERSION_SV;
			bb_serverSend((char*)&gameVersion, sizeof(net_svcl_gameversion), NET_SVCL_GAMEVERSION, clientID);
			if (gameVar.c_netlog)
				console->add(CString("server> [net] slot %i for babonetID=%i: sent NEWPLAYER (all) + GAMEVERSION %i", playerID, (int)clientID, GAME_VERSION_SV), true);
		}
		/*PlayerStats* ps = getStatsFromCache(game->players[playerID]->userID);
		if (ps != 0)
			ps->MergeStats(game->players[playerID]);*/
	}
	else if (clientID == BBNET_ERROR)
	{
		// Une erreur !!! On arr�e tout !!!
		console->add(CString("\x3> Error : %s", bb_serverGetLastError()), true);
		needToShutDown = true;
	}
	else if (clientID < 0)
	{
		joined.erase((unsigned long)-clientID);
		// On client a disconnect�
		for (int i=0;i<MAX_PLAYER;++i)
		{
			if (game->players[i])
			{
				if (game->players[i]->babonetID == -clientID)
				{
					// Save stats to cache
					if (game->players[i]->timePlayedCurGame > EPSILON)
						cacheStats(game->players[i]);
					// On cancel le vote si on pensait le kicker!
					if (game->voting.votingInProgress)
					{
						CString com = game->voting.votingWhat;
						CString command = com.getFirstToken(' ');
						if (command == "kick" || command == "ban")
						{
							if (com == textColorLess(game->players[i]->name))
							{
								//--- CANCEL THE VOTE!
								net_svcl_vote_result voteResult;
								voteResult.passed = false;
								bb_serverSend((char*)(&voteResult), sizeof(net_svcl_vote_result), NET_SVCL_VOTE_RESULT);
							}
						}
						else if (command == "kickid" || command == "banid")
						{
							if (com.toInt() == i)
							{
								//--- CANCEL THE VOTE!
								net_svcl_vote_result voteResult;
								voteResult.passed = false;
								bb_serverSend((char*)(&voteResult), sizeof(net_svcl_vote_result), NET_SVCL_VOTE_RESULT);
							}
						}
					}
					// On le disconnect !!
					console->add(CString("\x3> Player disconnected : %s ID:%i", game->players[i]->name.s, i), true);
					if (gameVar.c_netlog)
						console->add(CString("server> [net] TCP link lost for babonetID=%i, cleared slot %i", -clientID, i), true);
					ZEVEN_SAFE_DELETE(game->players[i]);
					net_svcl_player_disconnect playerDisconnect;
					playerDisconnect.playerID = (char)i;
					bb_serverSend((char*)&playerDisconnect,sizeof(net_svcl_player_disconnect),NET_SVCL_PLAYER_DISCONNECT,0);
					break;
				}
			}
		}
	}
}



#include "CMaster.h"
//
// On envoit les info au master
//
void Server::sendServerInfo()
{
	if (master && gameVar.sv_gamePublic)
		master->sendGameInfo(this);
}

//void Server::SendGlobalBan( CString nick , CString IP , int duration )
//{
//	// lets tell master server we want to send him a global ban
//	if(master)
//	{
//
//		// build ou packet
//
//		master->sendPacket(
//	}
//}

//
// One player's position to one human (ROBO-360: every tick, or on the legacy schedule)
//
void Server::sendCoordFrame(int to, int j)
{
	const Player* from = game->players[j];
	net_clsv_svcl_player_coord_frame playerCoordFrame;
	playerCoordFrame.playerID = (char)j;
	playerCoordFrame.babonetID = from->babonetID;
	playerCoordFrame.frameID = from->currentCF.frameID;
	playerCoordFrame.mousePos[0] = (short)(from->currentCF.mousePosOnMap[0] * 100);
	playerCoordFrame.mousePos[1] = (short)(from->currentCF.mousePosOnMap[1] * 100);
	playerCoordFrame.mousePos[2] = (short)(from->currentCF.mousePosOnMap[2] * 100);
	playerCoordFrame.position[0] = (short)(from->currentCF.position[0] * 100);
	playerCoordFrame.position[1] = (short)(from->currentCF.position[1] * 100);
	playerCoordFrame.position[2] = (short)(from->currentCF.position[2] * 100);
	playerCoordFrame.vel[0] = (char)(from->currentCF.vel[0] * 10);
	playerCoordFrame.vel[1] = (char)(from->currentCF.vel[1] * 10);
	playerCoordFrame.vel[2] = (char)(from->currentCF.vel[2] * 10);
	playerCoordFrame.camPosZ = 0;
	bb_serverSend((char*)&playerCoordFrame, sizeof(net_clsv_svcl_player_coord_frame), NET_CLSV_SVCL_PLAYER_COORD_FRAME, game->players[to]->babonetID, NET_UDP);
}

//
// Pour l'updater
//
void Server::update(float delay)
{
	if (game && isRunning)
	{
		validator.update(delay);
		adminApi.update(delay);
	/*	if (infoSendDelay == 0)
		{
			infoSendDelay = 0;
		}*/
		infoSendDelay += delay;
		if (infoSendDelay > 20)
		{
			sendServerInfo();
			infoSendDelay = 0;
		}

		// Check to see if we have auth request responses
		if( authRequests.size() > 0 )
		{
			// Since deleting from a vector invaldates the iterator, we'll add to another
			// vector and swap.
			std::vector<CCurl*> stillRunning;

			// Iterate through requests
			for(std::vector<CCurl*>::iterator i = authRequests.begin(); i != authRequests.end(); ++i)
			{
				CCurl* request = (*i);
				if(!request->isRunning())
				{
					console->add(CString("[Auth] Response (%i bytes) recieved",request->recieved()));

					// Get player id
					int id = *((int*)request->userData());
					delete (int*)request->userData();

					// Get user id
					if(request->recieved() > 0 && game->players[id] && request->recieved() < MAX_CARAC - 1)
					{
						CString temp = CString("%s", request->response().c_str() );
						int userID = temp.toInt();

						// Set player's id
						if(userID > 0)
						{
							game->players[id]->userID = userID;
							console->add(CString("[Auth] %s authenticated with id %i", game->players[id]->name.s, userID), true);
							/*PlayerStats* ps = getStatsFromCache(game->players[id]->userID);
							if (ps != 0)
							{
								ps->MergeStats(game->players[id]);

								net_svcl_player_update_stats playerStats;
								playerStats.playerID = (char)id;
								playerStats.kills = (short)game->players[id]->kills;
								playerStats.deaths = (short)game->players[id]->deaths;
								playerStats.score = (short)game->players[id]->score;
								playerStats.returns = (short)game->players[id]->returns;
								playerStats.flagAttempts = (short)game->players[id]->flagAttempts;
								playerStats.timePlayedCurGame = game->players[id]->timePlayedCurGame;

								for (int i=0;i<MAX_PLAYER;++i)
								{
									if (game->players[i])
										bb_serverSend((char*)&playerStats, sizeof(net_svcl_player_update_stats), NET_SVCL_PLAYER_UPDATE_STATS, game->players[i]->babonetID);
								}
							}*/
						}
						else
						{
							console->add(CString("[Auth] %s failed authentication", game->players[id]->name.s), true);
							//// If this is a match server, kick unauthorized players
							//bb_serverDisconnectClient(game->players[id]->babonetID);
							//ZEVEN_SAFE_DELETE(game->players[id]);
							//net_svcl_player_disconnect playerDisconnect;
							//playerDisconnect.playerID = (char)id;
							//bb_serverSend((char*)&playerDisconnect,sizeof(net_svcl_player_disconnect),NET_SVCL_PLAYER_DISCONNECT,0);
						}

					}

					// We're done, delete it
					delete *i;
				}
				else
					stillRunning.push_back(*i);
			}

			authRequests.swap(stillRunning);
		}

		if (reportUploads.size() > 0)
		{
			std::vector<CCurl*>::iterator it = reportUploads.begin();
			for (; it != reportUploads.end(); )
			{
				if ((*it)->isRunning() == false)
				{
					std::string response = (*it)->response();
					if (!response.empty() && response.size() <= 480)
						console->add(CString("\x2Report Sent: %s", response.c_str()), true);
					else
						console->add("\x2Report Failure: Sent, but no response recieved.", true);
					
					delete (*it);
					it = reportUploads.erase(it);
				}
				else
					it++;
			}
		}

		if( gameVar.sv_gamePublic && master )
		{
			//check to see if we have answers from our banned query
			for( int i=0; i<64; i++ )
			{
				if( master->BannedAnswers[i].ID != -1 )
				{
					//the guy is banned
					const int id = master->BannedAnswers[i].ID; // R4: from the master; the player may have left
					if( master->BannedAnswers[i].Answer && id >= 0 && id < MAX_PLAYER && game->players[id] )
					{
						dropSlot(id, "master_ban");
					}
					master->BannedAnswers[i].ID = -1;
					master->BannedAnswers[i].Answer = -1;
				}
			}
		}

		DelayedKicksMap::iterator it = delayedKicks.begin(), itTmp;
		for (; it != delayedKicks.end(); )
		{
			it->second.timeToKick -= delay;
			if (it->second.timeToKick < 0.0)
			{
				// kick
				if( game->players[it->second.playerID] &&
					game->players[it->second.playerID]->babonetID == it->second.babonetID)
				{
					dropSlot(it->second.playerID, "delayed_kick");
				}
				itTmp = it;
				it++;
				delayedKicks.erase(itTmp);
			}
			else
				it++;
		}
		
		// On update le server
		updateNet(delay, false);

		// On check si on change pas de map
		if (changeMapDelay > 0)
		{
			changeMapDelay -= delay;
			if (changeMapDelay <= 0)
			{
				changeMapDelay = 0;
				game->resetGameType(gameVar.sv_gameType);
				// On load la new map
				CString lastMap = game->mapName;
				game->mapName = nextMap;
				game->createMap();
				while((!game->map || !IsMapValid(*game->map, game->gameType)) && mapList.size() > 0)
				{
					console->add("\x4> Map is missing some entities, removing it from the list");
					needToShutDown = false;
					isRunning = true;
					CString mapNameTemp("%s", game->mapName.s);
					game->mapName = "";
					removemap(mapNameTemp);
					game->mapName = mapNameTemp;
					game->mapName = queryNextMap();
					game->createMap();
				}
				if (!game->map) 
				{
					needToShutDown = true;
					isRunning = false;
					return;
				}
				else
				{
					// On le dit au autres
					net_svcl_map_change mapChange;
					memcpy(mapChange.mapName, game->map->mapName.s, strlen(game->map->mapName.s)+1);
					mapChange.gameType = gameVar.sv_gameType;
					bb_serverSend((char*)&mapChange, sizeof(net_svcl_map_change), NET_SVCL_MAP_CHANGE, 0);

					// On change le round �playing
					net_svcl_round_state roundState;
					game->roundState = GAME_PLAYING;
					roundState.newState = game->roundState;
					roundState.reInit = true; // On remets tout �0, les scores etc
					bb_serverSend((char*)&roundState, sizeof(net_svcl_round_state), NET_SVCL_GAME_STATE, 0);
				}
			}
		}

		// On change le type de game??
		if (gameVar.sv_gameType != game->gameType)
		{
			game->resetGameType(gameVar.sv_gameType);
		}

		// On update le timing de la game
		if (game->gameTimeLeft > 0) game->gameTimeLeft -= delay;
		if (game->roundTimeLeft > 0) game->roundTimeLeft -= delay;
		if (game->gameTimeLeft < 0)
		{
			game->gameTimeLeft = 0;

			// On a fini la partie! Next map
		}
		if (game->roundTimeLeft < 0)
		{
			game->roundTimeLeft = 0;

			// On a fini le round! Next round
		}

		// On check si on a pas fini un round ou une game
		if (game->roundState == GAME_PLAYING)
		{
			bool changeRoundState = false;

			// � c le plus simple
			if (game->gameType == GAME_TYPE_DM)
			{
				if (game->gameTimeLeft == 0 && gameVar.sv_gameTimeLimit > 0)
				{
					game->roundState = GAME_DONT_SHOW;
					changeRoundState = true;
				} // Sinon c'est temps illimit�

				// On check si un joueur atteint pas le score max
				for (int i=0;i<MAX_PLAYER;++i)
				{
					if (game->players[i])
					{
						if (game->players[i]->score >= gameVar.sv_scoreLimit && gameVar.sv_scoreLimit > 0)
						{
							game->roundState = GAME_DONT_SHOW;
							changeRoundState = true;
							break;
						}
					}
				}
			}

			// TDM
			if (game->gameType == GAME_TYPE_TDM)
			{
				// On check si on attein pas les max de score
				if (game->blueScore == game->redScore && game->redScore >= gameVar.sv_scoreLimit && gameVar.sv_scoreLimit > 0)
				{
					game->roundState = GAME_DRAW;
					changeRoundState = true;
				}
				else if (game->blueScore >= gameVar.sv_scoreLimit && gameVar.sv_scoreLimit > 0)
				{
					game->roundState = GAME_BLUE_WIN;
					changeRoundState = true;
				}
				else if (game->redScore >= gameVar.sv_scoreLimit && gameVar.sv_scoreLimit > 0)
				{
					game->roundState = GAME_RED_WIN;
					changeRoundState = true;
				}

				if (game->gameTimeLeft == 0 && gameVar.sv_gameTimeLimit > 0)
				{
					game->roundState = GAME_DONT_SHOW;
					changeRoundState = true;
				}
			}

			// Le mode CTF, assez simple aussi
			if (game->gameType == GAME_TYPE_CTF)
			{
				// On check si on attein pas les max de score
				if (game->blueWin == game->redWin && game->redWin >= gameVar.sv_winLimit && gameVar.sv_winLimit > 0)
				{
					game->roundState = GAME_DRAW;
					changeRoundState = true;
				}
				else if (game->blueWin >= gameVar.sv_winLimit && gameVar.sv_winLimit > 0)
				{
					game->roundState = GAME_BLUE_WIN;
					changeRoundState = true;
				}
				else if (game->redWin >= gameVar.sv_winLimit && gameVar.sv_winLimit > 0)
				{
					game->roundState = GAME_RED_WIN;
					changeRoundState = true;
				}

				// On check si le temps est �oul�
				if (game->gameTimeLeft == 0 && gameVar.sv_gameTimeLimit > 0)
				{
					if (game->blueWin == game->redWin)
					{
						game->roundState = GAME_DRAW;
						changeRoundState = true;
					}
					else if (game->blueWin > game->redWin)
					{
						game->roundState = GAME_BLUE_WIN;
						changeRoundState = true;
					}
					else
					{
						game->roundState = GAME_RED_WIN;
						changeRoundState = true;
					}
				}
			}

			// Search and Destroy, le plus toff de tous (vu que les round sont entre coup�de petit round :S)
			if (game->gameType == GAME_TYPE_SND)
			{
				// On check si on attein pas les max de score
				if (game->blueWin == game->redWin && game->redWin >= gameVar.sv_winLimit && gameVar.sv_winLimit > 0)
				{
					game->roundState = GAME_DRAW;
					changeRoundState = true;
				}
				else if (game->blueWin >= gameVar.sv_winLimit && gameVar.sv_winLimit > 0)
				{
					game->roundState = GAME_BLUE_WIN;
					changeRoundState = true;
				}
				else if (game->redWin >= gameVar.sv_winLimit && gameVar.sv_winLimit > 0)
				{
					game->roundState = GAME_RED_WIN;
					changeRoundState = true;
				}

				// On check si le temps est �oul�(de la partie complete)
				if (game->gameTimeLeft == 0 && gameVar.sv_gameTimeLimit > 0)
				{
					if (game->blueWin == game->redWin)
					{
						game->roundState = GAME_DRAW;
						changeRoundState = true;
					}
					else if (game->blueWin > game->redWin)
					{
						game->roundState = GAME_BLUE_WIN;
						changeRoundState = true;
					}
					else
					{
						game->roundState = GAME_RED_WIN;
						changeRoundState = true;
					}
				}

				// On check si la bomb n'explose pas!

			}

			if (changeRoundState)
			{
				if (gameVar.sv_report && (game->roundState == GAME_RED_WIN ||
					game->roundState == GAME_BLUE_WIN || game->roundState == GAME_DRAW))
				{
					console->add("\x2Updating Stats Cache", true);
					updateStatsCache();

					ReportGen repGen;
					CUrlData data;
					data.add("action", "report");

					console->add("\x2Generating Report", true);
					data.add("report", (char*)repGen.genReport().c_str(), CUrlData::BASE64);

					for (size_t i = 0; i < reportUploadURLs.size(); i++)
					{
						console->add(CString("\x2Sending Report to: %s", reportUploadURLs[i].c_str()), true);
						CCurl* request = new CCurl(reportUploadURLs[i].c_str(), data.get());
						reportUploads.push_back(request);
						request->start();
					}
				}
				clearStatsCache();

				changeMapDelay = 10; // Pour dire qu'on change de map apres le round
				nextMap = queryNextMap();
				net_svcl_round_state roundState;
				roundState.newState = game->roundState;
				roundState.reInit = false;
				bb_serverSend((char*)&roundState, sizeof(net_svcl_round_state), NET_SVCL_GAME_STATE, 0);
			}
		}



		// Est-ce que la babonet veut nous dire de quoi?
	/*	CString message = bb_serverGetLastMessage();
		if (!message.isNull())
		{
			console->add(CString("\x9> babonet : %s", message.s), true);
		}*/

		// On recv les messages
		char * buffer;
		int messageID;
		int size;
		UINT4 babonetID;
		while ((buffer = bb_serverReceive(babonetID, messageID, &size)))
		{
			// On g�e les messages re�the 
			recvPacket(buffer, size, messageID, babonetID);
		}

		dropStalledJoins(delay);
		updateBots(delay);

		int nbPlayers = 0;
		// On update et send les ping
		for (int i=0;i<MAX_PLAYER;++i)
		{
			if (game->players[i])
			{
				nbPlayers++;
				if (game->players[i]->isBot)
					continue; // no connection to ping

				// No heartbeat while the client is still loading, or hasn't spawned yet
				// (team pick / intro): it may not be pumping the network loop.
				if (game->players[i]->status == PLAYER_STATUS_LOADING)
					continue;
				if (game->players[i]->status == PLAYER_STATUS_DEAD &&
					game->players[i]->timeAlive < EPSILON)
					continue;

				if (!game->players[i]->waitForPong)
				{
					// On est pret �lui envoyer un ping?
					if (game->players[i]->currentPingFrame >= 30)
					{
						game->players[i]->currentPingFrame = 0;
						game->players[i]->waitForPong = true;
						game->players[i]->connectionInterrupted = false;

						// On lui send son pingdlidou
						net_svcl_ping ping;
						memset(&ping, 0, sizeof(ping));
						ping.playerID = char(i); // Ici on s'en occupe pas du ID
						bb_serverSend((char*)&ping,sizeof(net_svcl_ping),NET_SVCL_PING,game->players[i]->babonetID);
						continue;
					}
				}
				else
				{
					if (game->players[i]->currentPingFrame > game->players[i]->ping)
					{
						// On a d�ass�l'encient ping, on le met �jour (pour les updates l�
						game->players[i]->ping = game->players[i]->currentPingFrame;
					}
					if (game->players[i]->currentPingFrame > 30)
					{
						long saveFrame = game->players[i]->currentCF.frameID;
						game->players[i]->currentCF = game->players[i]->netCF1; // Pour les autres joueurs
						game->players[i]->currentCF.frameID = saveFrame;
						game->players[i]->connectionInterrupted = true;
						game->players[i]->sendPosFrame = 0; // On interrupt sont envoit de data non important (coordFrame), pour al�er le tout
					}

					// Est-ce que � fait trop longtemps qu'on attends l�??
					if (game->players[i]->currentPingFrame > 300) // ouf � fait 3sec l� on est assez tolerant:P
					{
						// Save stats to cache
						if (game->players[i]->timePlayedCurGame > EPSILON)
							cacheStats(game->players[i]);
						// Connection interrupted (on le disconnect, on est s��e)
						console->add("\x3> Disconnecting client, no respond since 3sec", true);
						dropSlot(i, "no_PONG");
						continue;
//						connectionInterrupted = true;
//						game->players[i]->currentCF = game->players[i]->netCF1; // Pour les autres joueurs
					}
				}
				// On incr�ente son ping
				game->players[i]->currentPingFrame++;
			}
		}

		for (int i=0;i<MAX_PLAYER;++i)
		{
			if (game->players[i] && !game->players[i]->isBot) // no ping, idle or join-message rules for a bot
			{
				if (game->players[i]->babySitTime <= EPSILON && game->players[i]->ping * 33 > gameVar.sv_maxPing && gameVar.sv_maxPing != 0)
				{
					game->players[i]->pingOverMax += delay;
					if (game->players[i]->pingOverMax > maxTimeOverMaxPing)
					{
						//console->add(CString("\x3> Client exceeded max ping for over %.0f seconds", maxTimeOverMaxPing), true);
						sendText(game->players[i]->babonetID, "lang_server_maxPing");
						console->sendCommand(CString("moveid %d %d", PLAYER_TEAM_SPECTATOR,
							game->players[i]->playerID));

						game->players[i]->pingOverMax = 0;
					}
				}
				else
					game->players[i]->pingOverMax = 0.0f;

				if (gameVar.sv_autoSpectateWhenIdle && game->players[i] &&
					(game->players[i]->timeIdle > gameVar.sv_autoSpectateIdleMaxTime) &&
					(game->players[i]->teamID == PLAYER_TEAM_RED ||
					game->players[i]->teamID == PLAYER_TEAM_BLUE))
				{
					console->add(CString("\x3> Too much idling, not enough playing"), true);
					//console->sendCommand(CString("kickid %d", game->players[i]->playerID));
					console->sendCommand(CString("moveid %d %d", PLAYER_TEAM_SPECTATOR,
						game->players[i]->playerID));
				}
				if(gameVar.sv_sendJoinMessage && game->players[i]->timeInServer > 1.0f && game->players[i]->timeInServer < 1.0f+delay)
				{
					CString sendPlayerJoinMessage("sayid %d ",game->players[i]->playerID);
					sendPlayerJoinMessage+=gameVar.sv_joinMessage;
					sendPlayerJoinMessage+="\0";
					console->sendCommand(sendPlayerJoinMessage);
				}
			}
		}

		// On update le jeu (� c'est autant client que server side)
		game->update(delay);

		// On check pour sender les coordframes des players au autres players s'il en ont le temps
		if (game->roundState == GAME_PLAYING)
		{
			net_svcl_minibot_coord_frame minibotCoordFrame;
			// ROBO-360: each human gets every other living player's position every tick, bots included, whatever
			// the population or its ping. The schedule below keeps minibots, ping reports and timer sync.
			if (gameVar.sv_positionEveryTick)
				for (int i = 0; i < MAX_PLAYER; i++)
				{
					Player* to = game->players[i];
					if (!to || to->isBot) // a bot has no connection to send to
						continue;
					if (to->waitForPong && to->currentPingFrame > 30) // connection interrupted: no unimportant data
						continue;
					for (int j = 0; j < MAX_PLAYER; ++j)
						if (j != i && game->players[j] && game->players[j]->status == PLAYER_STATUS_ALIVE)
							sendCoordFrame(i, j);
				}
			for (int i=0;i<MAX_PLAYER;i++)
			{
				if (game->players[i] && !game->players[i]->isBot) // a bot has no connection to send to
				{
					game->players[i]->sendPosFrame++;
					if (game->players[i]->sendPosFrame >= game->players[i]->avgPing && game->players[i]->sendPosFrame >= gameVar.sv_minSendInterval + nbPlayers/8)
					{
						game->players[i]->sendPosFrame = 0;

						// Lui il est ready �se faire envoyer les coordFrames
						for (int j=0;j<MAX_PLAYER;++j)
						{
							if (game->players[j])
							{
								// Coord frames go every tick above (ROBO-360) unless sv_positionEveryTick is off
								if (!gameVar.sv_positionEveryTick && j != i && game->players[j]->status == PLAYER_STATUS_ALIVE)
									sendCoordFrame(i, j);

								if (game->players[j]->status == PLAYER_STATUS_ALIVE)
								{
									//--- Mini bot?
									if (game->players[j]->minibot)
									{
										minibotCoordFrame.playerID = (char)j;
										minibotCoordFrame.babonetID = game->players[j]->babonetID;
										minibotCoordFrame.frameID = game->players[j]->currentCF.frameID;
										minibotCoordFrame.mousePos[0] = (short)(game->players[j]->minibot->currentCF.mousePosOnMap[0] * 100);
										minibotCoordFrame.mousePos[1] = (short)(game->players[j]->minibot->currentCF.mousePosOnMap[1] * 100);
										minibotCoordFrame.mousePos[2] = (short)(game->players[j]->minibot->currentCF.mousePosOnMap[2] * 100);
										minibotCoordFrame.position[0] = (short)(game->players[j]->minibot->currentCF.position[0] * 100);
										minibotCoordFrame.position[1] = (short)(game->players[j]->minibot->currentCF.position[1] * 100);
										minibotCoordFrame.position[2] = (short)(game->players[j]->minibot->currentCF.position[2] * 100);
										minibotCoordFrame.vel[0] = (char)(game->players[j]->minibot->currentCF.vel[0] * 10);
										minibotCoordFrame.vel[1] = (char)(game->players[j]->minibot->currentCF.vel[1] * 10);
										minibotCoordFrame.vel[2] = (char)(game->players[j]->minibot->currentCF.vel[2] * 10);
										
										bb_serverSend((char*)&minibotCoordFrame, sizeof(net_svcl_minibot_coord_frame), NET_SVCL_MINIBOT_COORD_FRAME, game->players[i]->babonetID, NET_UDP);
									}
								}

								// On shoot aussi le ping de ce joueur
								net_svcl_player_ping playerPing;
								playerPing.playerID = (char)j;
								playerPing.ping = (short)game->players[j]->ping;
								bb_serverSend((char*)&playerPing,sizeof(net_svcl_player_ping),NET_SVCL_PLAYER_PING, game->players[i]->babonetID, NET_UDP);
							}
						}

				/*		for (j=0;j<(int)game->projectiles.size();++j)
						{
							Projectile * projectile = game->projectiles[j];

							if (projectile->projectileID >= (int)game->projectiles.size() || projectile->projectileID < 0)
							{
								console->add(CString("\x9> Server warning, trying to send a projectile with an out of range index : %i", j));
								continue;
							}

							net_svcl_projectile_coord_frame projectileCoordFrame;
							projectileCoordFrame.frameID = projectile->currentCF.frameID;
							projectileCoordFrame.projectileID = projectile->projectileID;
							projectileCoordFrame.position[0] = (short)(projectile->currentCF.position[0] * 100);
							projectileCoordFrame.position[1] = (short)(projectile->currentCF.position[1] * 100);
							projectileCoordFrame.position[2] = (short)(projectile->currentCF.position[2] * 100);
							projectileCoordFrame.vel[0] = (char)(projectile->currentCF.vel[0] * 10);
							projectileCoordFrame.vel[1] = (char)(projectile->currentCF.vel[1] * 10);
							projectileCoordFrame.vel[2] = (char)(projectile->currentCF.vel[2] * 10);
							projectileCoordFrame.uniqueID = projectile->uniqueID;
							bb_serverSend((char*)&projectileCoordFrame, sizeof(net_svcl_projectile_coord_frame), NET_SVCL_PROJECTILE_COORD_FRAME, game->players[i]->babonetID, NET_UDP);
						}*/

						// On shoot les info sur les horloges du server
						net_svcl_synchronize_timer synchronizeTimer;
						synchronizeTimer.frameID = frameID;
						synchronizeTimer.gameTimeLeft = game->gameTimeLeft;
						synchronizeTimer.roundTimeLeft = game->roundTimeLeft;
						bb_serverSend((char*)&synchronizeTimer, sizeof(net_svcl_synchronize_timer), NET_SVCL_SYNCHRONIZE_TIMER, game->players[i]->babonetID, NET_UDP);
					}
				}
			}

			// On check pour les flag
			if (game)
			{
				//--- Run the auto balance au 2mins
				if ((game->gameType == GAME_TYPE_TDM || game->gameType == GAME_TYPE_CTF) &&
					gameVar.sv_autoBalance)
				{
					if (autoBalanceTimer == 0)
					{
						//--- Count how much player in each team
						std::vector<Player*> reds;
						std::vector<Player*> blues;
						for (int i=0;i<MAX_PLAYER;++i)
						{
							if (game->players[i])
							{
								if (game->players[i]->teamID == PLAYER_TEAM_RED)
								{
									reds.push_back(game->players[i]);
								}
								else if (game->players[i]->teamID == PLAYER_TEAM_BLUE)
								{
									blues.push_back(game->players[i]);
								}
							}
						}

						//--- Check if they are even
						if ((int)reds.size() < (int)blues.size() - 1 ||
							(int)blues.size() < (int)reds.size() - 1)
						{
							//--- Send autobalance notification
							autoBalanceTimer = (float)gameVar.sv_autoBalanceTime;
							bb_serverSend(0,0,NET_SVCL_AUTOBALANCE,0);
						}
					}
					else
					{
						if (autoBalanceTimer > 0)
						{
							autoBalanceTimer -= delay;
							if (autoBalanceTimer < 0)
							{
								autoBalanceTimer = 0;
								autoBalance();
							}
						}
					}
				}
				else
				{
					autoBalanceTimer = 0;
				}

				//--- Run game type specific update
				if (game->map && game->gameType == GAME_TYPE_DM)
				{
					//...
				}
				else if (game->map && game->gameType == GAME_TYPE_TDM)
				{
					//...
				}
				else if (game->map && game->gameType == GAME_TYPE_CTF)
				{
					updateCTF(delay);
				}
				else if (game->map && game->gameType == GAME_TYPE_SND)
				{
               // Every minute, new spawn-slots and respawn everyone
               if (game->roundTimeLeft == 0)
               {

                  game->roundTimeLeft = gameVar.sv_roundTimeLimit;

                  // Reset all spawn slots
                  for (int j=0;j<MAX_PLAYER;++j)
						{
                     if (game->players[j])
                        {
                        game->players[j]->spawnSlot = -1;
                        }
                  }

            // Reset all spawn slots
                  for (int j=0;j<MAX_PLAYER;++j)
						{
                     if ( (game->players[j]) && (game->players[j]->teamID == PLAYER_TEAM_BLUE || game->players[j]->teamID == PLAYER_TEAM_RED))
                        {
                        net_svcl_player_hit playerHit;
				            playerHit.damage = -100;
                        playerHit.playerID = game->players[j]->playerID;
				            playerHit.fromID = (char)game->players[j]->playerID;
				            playerHit.weaponID = 0;
				            playerHit.vel[0] = 0;
				            playerHit.vel[1] = 0;
				            playerHit.vel[2] = 1;
				            bb_serverSend((char*)&playerHit,sizeof(net_svcl_player_hit),NET_SVCL_PLAYER_HIT,0);
                        }                        
                  }
               }               
				}
			}
		}

		// On update le server
		updateNet(delay, true);
	}

	// Transfer maps
	int bytesSent = 0;
	int bytesPerFrame = int(gameVar.sv_maxUploadRate * 1024 / 30);
	std::vector<SMapTransfer> temp;

	for(std::size_t i = 0; i < mapTransfers.size(); ++i)
	{
		// Limit upload rate
		if(bytesSent > bytesPerFrame)
		{
			// If a player can't get a chunk this time, make sure
			// the transfer is kept
			temp.push_back(mapTransfers[i]);
			continue;
		}

		// Open map
        if (mapTransfers[i].mapName != "") {
            CString filename("%s", bv2::mapFileForRead(mapTransfers[i].mapName.s).c_str());
            FILE* fic = fopen(filename.s, "rb");

            if (fic)
            {
                net_svcl_map_chunk chunk;

                // Read in a chunk
                fseek(fic, 250 * mapTransfers[i].chunkNum, SEEK_SET);
                chunk.size = (unsigned short)fread(chunk.data, 1, 250, fic);

                // Send chunk
                bb_serverSend((char*)&chunk, sizeof(net_svcl_map_chunk), NET_SVCL_MAP_CHUNK, mapTransfers[i].uniqueClientID);

                // Accumulate bytes sent
                bytesSent += 250;

                // If some data was sent, keep this transfer
                if(chunk.size != 0) 
                {
                    mapTransfers[i].chunkNum++;
                    temp.push_back(mapTransfers[i]);
                }
                fclose(fic); // R1: only a file that opened (a missing map ends the transfer)
            }
        }
	}

	// Replace old transfer list
	mapTransfers.swap(temp);


	frameID++;
}

bool Server::filterMapFromRotation(const mapInfo & map)
{
	int nbPlayer = 0;
	for (int i = 0; i <MAX_PLAYER; ++i)
	{
		if ((game->players[i]) && 
			((game->players[i]->teamID == PLAYER_TEAM_BLUE)||(game->players[i]->teamID == PLAYER_TEAM_RED)))
		{
			nbPlayer++;
		}
	}
	if(nbPlayer < 2)
		nbPlayer = 2;
	float tilesPerBabo = map.mapArea/(float)nbPlayer;
	if (tilesPerBabo < gameVar.sv_minTilesPerBabo || (tilesPerBabo > gameVar.sv_maxTilesPerBabo && gameVar.sv_maxTilesPerBabo != 0))
		return false;
	return true;
}

//
// Auto balance
//
void Server::autoBalance()
{
	//--- Voil� on autobalance les teams
	std::vector<Player*> reds;
	std::vector<Player*> blues;
	for (int i=0;i<MAX_PLAYER;++i)
	{
		if (game->players[i])
		{
			if (game->players[i]->teamID == PLAYER_TEAM_RED)
			{
				reds.push_back(game->players[i]);
			}
			else if (game->players[i]->teamID == PLAYER_TEAM_BLUE)
			{
				blues.push_back(game->players[i]);
			}
		}
	}

	// R8: move half the difference, a different player each time (one player moved again and again before), and
	// broadcast the team the player actually got (toTeam, or spectator if not approved). The carried flag's index
	// equals toTeam.
	auto balance = [this](std::vector<Player*> & from, int toTeam, int nbToSwitch)
	{
		while (nbToSwitch > 0 && !from.empty())
		{
			//--- Bon... comment on choisi les candidats, c'est simple, on switch les plus poche (le moins de temps joue)
			int switchID = -1;
			for (int i = (int)from.size() - 1; i >= 0; i--)
			{
				if (game->map->flagState[toTeam] == from[i]->playerID) continue; // never the flag carrier
				if (switchID == -1 || from[switchID]->timePlayedCurGame > from[i]->timePlayedCurGame)
					switchID = i;
			}
			if (switchID == -1) return;
			Player * player = from[switchID];
			from.erase(from.begin() + switchID);
			player->teamID = game->assignPlayerTeam(player->playerID, toTeam);
			//--- Switch him team: on l'envoit a tout le monde
			net_clsv_svcl_team_request teamRequest;
			teamRequest.playerID = player->playerID;
			teamRequest.teamRequested = player->teamID;
			bb_serverSend((char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST, 0);
			nbToSwitch--;
		}
	};

	//--- Check if they are uneven
	if ((int)reds.size() < (int)blues.size() - 1)
		balance(blues, PLAYER_TEAM_RED, ((int)blues.size() - (int)reds.size()) / 2);
	else if ((int)blues.size() < (int)reds.size() - 1)
		balance(reds, PLAYER_TEAM_BLUE, ((int)reds.size() - (int)blues.size()) / 2);
}



//
// Pour modifier une variable remotly
//
void Server::sendSVChange(CString varCom)
{
	if(varCom == "sv_nukeReload")
	{
		gameVar.weapons[WEAPON_NUCLEAR]->fireDelay = gameVar.sv_nukeReload;
	}
	char name[64];
	if (sscanf(varCom.s, "set %63s", name) == 1 && dksvarIsSecret(name)) return; // passwords never go to clients (Q-S5)
	if (varCom.len() > 79) varCom.resize(79); // svChange holds 79 characters and the '\0'
	net_svcl_sv_change svChange;
	memcpy(svChange.svChange, varCom.s, varCom.len()+1);
	bb_serverSend((char*)&svChange,sizeof(net_svcl_sv_change),NET_SVCL_SV_CHANGE,0);
}

void Server::nukeAll()
{
	for (int i = 0; i < MAX_PLAYER; i ++)
	{
		if(game->players[i] && (game->players[i]->teamID == PLAYER_TEAM_RED || game->players[i]->teamID == PLAYER_TEAM_BLUE))
		{
			net_svcl_explosion explosion;
			explosion.position[0] = game->players[i]->currentCF.position[0];
			explosion.position[1] = game->players[i]->currentCF.position[1];
			explosion.position[2] = game->players[i]->currentCF.position[2];
			explosion.normal[0] = 0;
			explosion.normal[1] = 0;
			explosion.normal[2] = 1;
			explosion.radius = gameVar.sv_nukeRadius;
			explosion.playerID = -1; // no owner: the client must not take it for the player's own minibot nuke
			bb_serverSend((char*)&explosion, sizeof(net_svcl_explosion), NET_SVCL_EXPLOSION, 0);
			game->radiusHit(game->players[i]->currentCF.position, gameVar.sv_nukeRadius, game->players[i]->playerID, WEAPON_NUCLEAR);
		}
	}
}

// Disconnects slot i and frees it now: bb_serverDisconnectClient raises no disconnect event for it
void Server::dropSlot(int i, const char * reason)
{
	if (gameVar.c_netlog)
		console->add(CString("server> [net] drop slot=%i reason=%s status=%i", i, reason, (int)game->players[i]->status), true);
	joined.erase(game->players[i]->babonetID);
	bb_serverDisconnectClient(game->players[i]->babonetID);
	ZEVEN_SAFE_DELETE(game->players[i]);
	net_svcl_player_disconnect playerDisconnect;
	playerDisconnect.playerID = (char)i;
	bb_serverSend((char*)&playerDisconnect, sizeof(net_svcl_player_disconnect), NET_SVCL_PLAYER_DISCONNECT, 0);
}

// A connection that never answers the join handshake (a port scanner) would hold its slot forever: the ping
// watchdog skips loading players. Only the handshake is timed; a client that passes it and then goes quiet
// while loading still keeps its slot, since a map download can take long.
void Server::dropStalledJoins(float delay)
{
	for (int i = 0; i < MAX_PLAYER; ++i)
	{
		if (game->players[i] && !joined.count(game->players[i]->babonetID) && (joinWait[i] += delay) > JOIN_TIMEOUT)
		{
			console->add(CString("\x3> Disconnecting %s, no join handshake after %.0f sec", game->players[i]->playerIP, JOIN_TIMEOUT), true);
			dropSlot(i, "join_timeout");
		}
	}
}

void Server::fromBot(int slot, int typeID, const void* data, int size)
{
	std::vector<char> wire((const char*)data, (const char*)data + size);
	recvPacket(wire.data(), size, typeID, game->players[slot]->babonetID);
}

void Server::updateBots(float delay)
{
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (bots[i] && (!game->players[i] || !game->players[i]->isBot))
			bots[i].reset(); // kicked or dropped
	if (!game->map)
		return;

	// Bring each team to its wanted bot count: a leaving bot is one not carrying a flag, dead first, then the newest
	int humans = 0, humansOn[2] = {0, 0}, botsOn[2] = {0, 0};
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (Player* p = game->players[i])
		{
			const int t = p->teamID == PLAYER_TEAM_BLUE ? 0 : p->teamID == PLAYER_TEAM_RED ? 1
																						   : -1;
			if (p->isBot)
			{
				// A bot moved to spectator still counts for its team: it asks to rejoin (Bot::update)
				const int playsFor = bots[i] ? bots[i]->team : p->teamID;
				++botsOn[playsFor == PLAYER_TEAM_BLUE ? 0 : 1];
			}
			else
			{
				++humans;
				if (t >= 0)
					++humansOn[t];
			}
		}
	const bots::Teams wanted = bots::wanted(humansOn[0], humansOn[1], humans, gameVar.sv_bots, gameVar.sv_maxPlayer);
	const int want[2] = {wanted.blue, wanted.red};
	for (int t = 0; t < 2; ++t)
	{
		const int team = t == 0 ? PLAYER_TEAM_BLUE : PLAYER_TEAM_RED;
		for (; botsOn[t] > want[t]; --botsOn[t])
		{
			int leaving = -1;
			float leavingScore = 1e9f;
			for (int i = 0; i < MAX_PLAYER; ++i)
			{
				const Player* p = game->players[i];
				if (!p || !p->isBot || !bots[i] || bots[i]->team != team)
					continue;
				const bool carrier = game->map->flagState[0] == i || game->map->flagState[1] == i;
				const float score = (carrier ? 1e6f : 0.0f) + (p->status == PLAYER_STATUS_ALIVE ? p->timeAlive : -1.0f);
				if (score < leavingScore)
				{
					leavingScore = score;
					leaving = i;
				}
			}
			if (leaving < 0)
				break;
			console->add(CString("server> %s\x8 left the game id:%d", game->players[leaving]->name.s, leaving), true);
			dropSlot(leaving, "bot");
			bots[leaving].reset();
		}
		for (; botsOn[t] < want[t]; ++botsOn[t])
		{
			int slot = -1;
			for (int i = 0; i < gameVar.sv_maxPlayer && slot < 0; ++i)
				if (!game->players[i])
					slot = i;
			if (slot < 0)
				break;
			// The lowest roster index no bot has, which picks the gun and skin
			bool used[MAX_PLAYER] = {};
			for (int i = 0; i < MAX_PLAYER; ++i)
				if (bots[i])
					used[bots[i]->rosterIndex % MAX_PLAYER] = true;
			int index = 0;
			while (used[index])
				++index;
			const UINT4 id = BOT_BABONET_ID + slot;
			game->createNewPlayerSV((int)id);
			Player* p = game->players[slot];
			p->isBot = true;
			p->ping = 0;
			// A random free name from the list, so all of them show over time; the roster index still picks the gun
			std::vector<std::string> taken;
			for (int i = 0; i < MAX_PLAYER; ++i)
				if (bots[i] && game->players[i])
					taken.push_back(game->players[i]->name.s);
			const int pick = bots::pickName(botNames, taken, rand());
			p->name = bots::name(botNames, pick >= 0 ? pick : index).c_str();
			joined.insert(id);
			validator.join(*p);
			// a random face no other bot wears (ROBO-258)
			std::vector<int> faces;
			for (int i = 0; i < MAX_PLAYER; ++i)
				if (bots[i])
					faces.push_back(bots[i]->face);
			bots[slot].reset(new Bot(slot, index, team, bv2::skins::pickFace(faces, rand())));
			net_clsv_svcl_player_info info = {};
			info.playerID = (int8_t)slot;
			snprintf(info.playerName, sizeof(info.playerName), "%s", p->name.s);
			bb_serverSend((char*)&info, sizeof(info), NET_CLSV_SVCL_PLAYER_INFO, 0);
			console->add(CString("server> %s\x8 joined the game id:%d", p->name.s, slot), true);
			net_clsv_svcl_team_request teamRequest = {};
			teamRequest.playerID = (int8_t)slot;
			teamRequest.teamRequested = (int8_t)team;
			fromBot(slot, NET_CLSV_SVCL_TEAM_REQUEST, &teamRequest, sizeof(teamRequest));
		}
	}

	bool any = false;
	for (int i = 0; i < MAX_PLAYER; ++i)
		any = any || bots[i];
	if (!any)
		return;
	const bots::World world = bots::buildWorld(*game);
	for (int i = 0; i < MAX_PLAYER; ++i)
		if (bots[i] && game->players[i])
			bots[i]->update(*this, world, delay);
}

void Server::nukePlayer(int i)
{
	if(game->players[i] && (game->players[i]->teamID == PLAYER_TEAM_RED || game->players[i]->teamID == PLAYER_TEAM_BLUE))
	{
		net_svcl_explosion explosion;
		explosion.position[0] = game->players[i]->currentCF.position[0];
		explosion.position[1] = game->players[i]->currentCF.position[1];
		explosion.position[2] = game->players[i]->currentCF.position[2];
		explosion.normal[0] = 0;
		explosion.normal[1] = 0;
		explosion.normal[2] = 1;
		explosion.radius = gameVar.sv_nukeRadius;
		explosion.playerID = -1; // no owner: the client must not take it for the player's own minibot nuke
		bb_serverSend((char*)&explosion, sizeof(net_svcl_explosion), NET_SVCL_EXPLOSION, 0);
		game->radiusHit(game->players[i]->currentCF.position, gameVar.sv_nukeRadius, game->players[i]->playerID, WEAPON_NUCLEAR);
	}
}

// A text players see, in each client's language (ROBO-322); babonetID 0 sends it to everyone
void Server::sendText(int babonetID, const char* key, const lang::Args& args)
{
	if (!game || !isRunning)
		return;
	net_svcl_text msg = servertext::make(key, args);
	console->add(CString("%s", msg.fallback), true); // data, not a format
	std::vector<char> wire = servertext::write(msg);
	bb_serverSend(wire.data(), (int)wire.size(), NET_SVCL_TEXT, babonetID);
}

//
// Pour chatter
//
void Server::sayall(CString message)
{
	if (message.isNull()) return;
	if (game && isRunning)
	{
		// On send � sur la network oui messieur
		net_clsv_svcl_chat chat_message;

	//	chat_message.fromID = game->thisPlayer->playerID;
		chat_message.teamID = PLAYER_TEAM_SPECTATOR - 1; // All player!

		// On insert la couleur d�endament du team 
		// (une fois apres le nom du joueur, parce que ce dernier a surement 
		// mis plein de caract�es de couleurs)
		message.insert(" : \x8", 0);

		// On insert le nom du joueur
		message.insert("console", 0);


		// Si le message est trop grand, on le resize
		if (message.len() > 49+80) message.resize(49+80);

		// Voil� on copie le finale
		memcpy(chat_message.message, message.s, sizeof(char) * (message.len() + 1));

		// Voil� on send � sur le network!
		bb_serverSend((char*)&chat_message, sizeof(net_clsv_svcl_chat), NET_CLSV_SVCL_CHAT, 0);
	}
}


void Server::cacheStats(const Player* player)
{
	if (player->userID == 0) // caching is only for logged users
		return;

	cacheStats(player, player->teamID);
}

void Server::cacheStats(const Player* player, int teamid)
{
	if (player->userID == 0) // caching is only for logged users
		return;

	//removeStatsFromCache(player->userID);
	PlayerStats* ps = new PlayerStats(player);
	ps->teamID = teamid;
	statsCache.insert(StatsCachePair(player->userID, ps));
}

PlayerStats* Server::getStatsFromCache(int userID)
{
	StatsCache::iterator it;
	if ((it = statsCache.find(userID)) != statsCache.end())
		return it->second;
	return 0;
}

void Server::removeStatsFromCache(int userID)
{
	StatsCache::iterator it;
	if ((it = statsCache.find(userID)) != statsCache.end())
	{
		delete it->second;
		statsCache.erase(it);
	}
}

void Server::clearStatsCache()
{
	StatsCache::iterator it;
	for (it = statsCache.begin(); it != statsCache.end(); it++)
		delete it->second;
	statsCache.clear();
}

void Server::updateStatsCache()
{
	//original cache may store few entries for player if he disconnected few times

	//cache that will store one cache element per team for each player
	StatsCache newCache;
	StatsCache::iterator it, itFound;

	std::pair<StatsCache::iterator, StatsCache::iterator> ret;

	for (it = statsCache.begin(); it != statsCache.end(); )
	{
		bool found = false;
		//check if player is in new cache
		//if yes, find cache element with same teamid and merge stats
		ret = newCache.equal_range(it->first);
		for (itFound = ret.first; itFound != ret.second; itFound++)
		{
			if (itFound->second->teamID == it->second->teamID)
			{
				itFound->second->MergeStats(it->second);
				found = true;
				break;
			}
		}

		//if not found, insert new
		if (found == false)
			newCache.insert(StatsCachePair(it->first, it->second));
		else
			delete it->second;	
		statsCache.erase(it++);
	}

	statsCache = newCache;
	newCache.clear();

	//do the same but with active players
	for (int i = 0; i < MAX_PLAYER; i++)
	{
		if (game->players[i] == 0 || game->players[i]->timePlayedCurGame < EPSILON)/* ||
			(game->players[i]->teamID != PLAYER_TEAM_BLUE &&
			game->players[i]->teamID != PLAYER_TEAM_RED))*/
			continue;
		bool found = false;
		PlayerStats* ps = new PlayerStats(game->players[i]);
		if (ps->userID == 0)
		{
			delete ps;
			continue;
		}
		//check if player is in new cache
		//if yes, find cache element with same teamid and merge stats
		ret = statsCache.equal_range(game->players[i]->userID);
		for (itFound = ret.first; itFound != ret.second; itFound++)
		{
			if (itFound->second->teamID == game->players[i]->teamID)
			{
				itFound->second->MergeStats(ps);
				found = true;
				break;
			}
		}
		//if not found, insert new
		if (found == false)
			statsCache.insert(StatsCachePair(game->players[i]->userID, ps));
		else
			delete ps;
	}
}

void Server::addDelayedKick(unsigned long _babonetID, int _playerID, float _timeToKick)
{
	// add to list
	if (delayedKicks.find(_babonetID) == delayedKicks.end())
	{
		delayedKickStruct dks(_babonetID, _playerID, _timeToKick);
		delayedKicks.insert(DelayedKicksPair(_babonetID, dks));
	}
}

#ifndef CONSOLE
//
// Pour le dessiner !?
//
void Server::render()
{
}
#endif


