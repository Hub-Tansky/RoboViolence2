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

#include "HudText.h"
#include "Paths.h"
#include "AssetRegistry.h"
#include "Console.h"
#include "FileIO.h"
#include "CMaster.h"
#include "Credentials.h"
#include "CrashReport.h"
#ifndef CONSOLE
#include "Autotest.h"
#include "KeyManager.h"
#	include "ReportScreen.h"
#	include "CStatus.h"
extern roboviolence2::Autotest * autotest; // main.cpp: the running --autotest, or null
#endif
#include "Scene.h"
#ifndef CONSOLE
#include "CMainTab.h"
#	include "EditorDialogs.h"
#	include "screengrab.h"
#endif
#include <algorithm>
#include <ctime>
#include <functional>
#include <map>
#include <string>



// Notre module principal
Console * console;

// La scene, par o nos messages consoles passent
extern Scene * scene;


#ifdef CONSOLE
void dkwForceQuit();
#endif

// Bans and unbans prove BV2_MASTER_BAN_PASS with an HMAC over the packet and the time; the password stays here (ADR 0038)
template <class Packet> static void signForMaster(Packet & packet, const char * password)
{
	packet.Time = (uint32_t)time(nullptr);
	credentials::signPacket(password, packet);
}



//
// Constructeurs
//
Console::Console(): displayEvents(true), m_maxCmdHistorySize(20), m_maxMsgHistorySize(300), m_historyMod(3)
{
	m_outputFilename = CString("%s", bv2::userFile("console.log").c_str());
	FileIO *fileIO = new FileIO(m_outputFilename, "wb");
	ZEVEN_SAFE_DELETE(fileIO);
	m_excludeFromLog.push_back("admin");
	m_excludeFromLog.push_back("cacheban");
	m_excludeFromLog.push_back("cacheunban");
#ifndef CONSOLE
	m_font = 0;
	m_isActive = false;
	m_vPos = 0;
	m_currentText = 0;
	recognitionVar = new char*[CONSOLE_MAX_RECOGNITION_VAR];
	for (int i=0;i<CONSOLE_MAX_RECOGNITION_VAR;++i)
	{
		recognitionVar[i] = new char[256]; // Pomal assez grand 256 pour un nom de variable + brief description
		recognitionVar[i][0] = '\0';
	}
	showRecognitionVar = false;
	curRecognitionVar = 0;
	locked = false;
	m_cmdHistoryID = -1;
	m_visibleMsgOffset = 0;
	SetDisplayEvents(true);
#endif
}

Console::Console(CString outputFilename): displayEvents(true), m_maxCmdHistorySize(20), m_maxMsgHistorySize(300), m_historyMod(3)
{
	m_outputFilename = outputFilename;
	SetDisplayEvents(true);
}



//
// Destructeur
//
Console::~Console()
{
#ifndef CONSOLE
	ZEVEN_SAFE_DELETE(m_currentText);
	m_eventMessages.clear();
	m_chatMessages.clear();
	if (m_font) dkfDeleteFont(&m_font);
	for (int i=0;i<CONSOLE_MAX_RECOGNITION_VAR;++i)
	{
		ZEVEN_SAFE_DELETE_ARRAY(recognitionVar[i]);
	}
	ZEVEN_SAFE_DELETE_ARRAY(recognitionVar);
#endif
}

//
// Pour ajouter une ligne
//
void Console::add(CString message, bool fromServer, bool isEvent)
{
#ifdef CONSOLE
	printf("%s\n", textColorLess(message).s);
#else
	if (autotest)
	{
		CString line = textColorLess(message);
		printf("%s\n", line.s);
		autotest->consoleLine(line.s);
	}
#endif

	if (isEvent == true)
		m_eventMessages.push_back(message);
	else
		m_chatMessages.push_back(message);

	//--- On Check s'il y a pas un joueur admin.
	//    Si oui on lui envoit tout les messages console
	if (scene && fromServer)
	{
		if (scene->server)
		{
			for (int i=0;i<MAX_PLAYER;++i)
			{
				if (scene->server->game->players[i])
				{
					if (scene->server->game->players[i]->isAdmin)
					{
#ifndef CONSOLE
						if (scene->client)
						{
							if (scene->client->game->thisPlayer == scene->server->game->players[i]) continue;
						}
#endif
						message = CString(">> ") + message;
						bb_serverSend(message.s,message.len() + 1, NET_SVCL_CONSOLE, scene->server->game->players[i]->babonetID);
					}
				}
			}
		}
	}


	if (gameVar.c_debug)
	{
		FileIO fileIO(m_outputFilename, "a");
		if (fileIO.isValid())
		{
			// avant de printer ? dans le fichier, il faut enlever les couleurs dans le texte
			int len = message.len();
			for (int i=0;i<len;++i)
			{
				if (message[i] >= '\x1' && message[i] <= '\x9')
				{
					message.remove(i);
					--i;
					--len;
				}
			}
			fileIO.putLine(message);
		}
	}
}


//
// Pour outputer dans un fichier (log meton)
//
void Console::output(CString filename)
{
	FileIO fileIO(filename, "w");

	if (fileIO.isValid())
	{
		for (int i=0;i<(int)m_eventMessages.size();fileIO.putLine(m_eventMessages[i++]));
	}
}


#ifndef CONSOLE
//
// Pour afficher la console
//
void Console::render()
{
  int i;
	if (m_vPos > 0)
	{
		CVector2i res = dkwGetResolution();

		// on print ?l'?ran les 10 dernier messages encouru
		dkglPushOrtho((float)res[0], (float)res[1]);
			glTranslatef(0,m_vPos,0);
			dkfBindFont(m_font);
			glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				draw::begin(draw::QUADS);
				draw::color(0, 0, 0, .75f);
				draw::vertex(0, -((gameVar.c_huge) ? 510 : 310));
				draw::color(.3f, .3f, .3f, .75f);
				draw::vertex(0, 0);
				draw::vertex(res[0], 0);
				draw::color(0, 0, 0, .75f);
				draw::vertex(res[0], -((gameVar.c_huge) ? 510 : 310));
				draw::end();
				glColor4f(.7f, .8f, 1, .75f);
				draw::begin(draw::QUADS);
				draw::vertex(0, 0);
				draw::vertex(0, 5);
				draw::vertex(res[0], 5);
				draw::vertex(res[0], 0);
				draw::end();
				glColor4f(.3f, .3f, .3f, .75f);
				draw::begin(draw::QUADS);
				draw::vertex(0, 5);
				draw::vertex(0, 35);
				draw::vertex(res[0], 35);
				draw::vertex(res[0], 5);
				draw::end();
				glColor4f(.7f, .8f, 1, .75f);
				draw::begin(draw::QUADS);
				draw::vertex(0, 35);
				draw::vertex(0, 40);
				draw::vertex(res[0], 40);
				draw::vertex(res[0], 35);
				draw::end();
				glEnable(GL_TEXTURE_2D);
				glColor3f(1,1,0);
				dkfPrint(30, res[0] - 190.0f, 5, 0, "F1 - events, F2 - chat");
				glColor3f(1,1,1);
				m_currentText->print(30, 20, 5, 0);
				glPushMatrix();
					const std::vector<CString>& displayMessages = GetActiveMessages();

					int linesPerPage;
					if (displayMessages.size() > 0)
						linesPerPage = (int)ceil(((gameVar.c_huge)?510:310) /
							dkfGetStringHeight(24, displayMessages[0].s));
					else
						linesPerPage = 0;
					for (i=m_visibleMsgOffset;
						i<min(m_visibleMsgOffset+linesPerPage,(int)displayMessages.size());
						++i)
					{
						if ((int)(displayMessages.size()) - 1 - i < 0) break;
						float height = dkfGetStringHeight(24, displayMessages[displayMessages.size()-i-1].s);
						glTranslatef(0,-height,0);
						// The TTF console font draws the old bitmap font's team marks as braces (ROBO-327)
						std::string line = ui::consoleLine(displayMessages[displayMessages.size() - i - 1].s, displayEvents);
						dkfPrint(24, 20, 0, 0, line.data());
					}
				glPopMatrix();
				if (showRecognitionVar)
				{
					glDisable(GL_TEXTURE_2D);
					draw::begin(draw::QUADS);
					draw::color(0, 0, 0, .75f);
					draw::vertex(0, 45);
					draw::color(.3f, .3f, .3f, .75f);
					draw::vertex(0, 45 + 30 * CONSOLE_MAX_RECOGNITION_VAR + 5);
					draw::vertex(res[0], 45 + 30 * CONSOLE_MAX_RECOGNITION_VAR + 5);
					draw::color(0, 0, 0, .75f);
					draw::vertex(res[0], 45);
					draw::end();
					glEnable(GL_TEXTURE_2D);
					glColor3f(1,1,1);
					glPushMatrix();

					// Render first normally
					dkfPrint(30, 40, 45, 0, recognitionVar[0]);
					glTranslatef(0,dkfGetStringHeight(30, recognitionVar[0]),0);					

					// If we are cycling, get the other matches
					CString temp = CString(recognitionVar[0]).getFirstToken(' ');
					if(lastRecognitionVar != "") 
						dksvarGetFilteredVar(lastRecognitionVar.s, recognitionVar, CONSOLE_MAX_RECOGNITION_VAR);

					// Render the rest
					for (i=curRecognitionVar+1;i<CONSOLE_MAX_RECOGNITION_VAR;++i)
					{
						dkfPrint(30, 40, 45, 0, recognitionVar[i]);
						float height = dkfGetStringHeight(30, recognitionVar[i]);
						glTranslatef(0,height,0);
					}

					// Restore the recognition vars
					if(lastRecognitionVar != "") 
						dksvarGetFilteredVar(temp.s, recognitionVar, CONSOLE_MAX_RECOGNITION_VAR);

					glPopMatrix();
				}
			glPopAttrib();
		dkglPopOrtho();
	}
}
#endif


//
// Pour updater la console (meton taper dedans, etc)
//
void Console::update(float delay)
{
	while ((int)m_eventMessages.size() > m_maxMsgHistorySize)//((gameVar.c_huge)?40:20))
		m_eventMessages.erase(m_eventMessages.begin()); // Thats it

	while ((int)m_chatMessages.size() > m_maxMsgHistorySize)
		m_chatMessages.erase(m_chatMessages.begin());

#ifndef CONSOLE
	if (m_isActive)
	{
		if (!m_currentText->haveFocus()) m_currentText->giveFocus();

		if (dkiGetState(DIK_F1) == DKI_DOWN)
			SetDisplayEvents(true);
		else if (dkiGetState(DIK_F2) == DKI_DOWN)
			SetDisplayEvents(false);

		// Si on l'a activ?
		if (m_currentText->isActivated())
		{
			CString command = *m_currentText;
			CString token = command.getFirstToken(' ');
			if (token == "-")
				token = command.getFirstToken(' ');
			if (std::find(m_excludeFromLog.begin(), m_excludeFromLog.end(), token) == m_excludeFromLog.end())
			{
				// Never echo (or log, or broadcast to remote admins) a secret: `set <*pass*> value`, `admin user pass`.
				CString echo = *m_currentText;
				CString probe = *m_currentText;
				CString first = probe.getFirstToken(' ');
				if (first == "-")
					first = probe.getFirstToken(' ');
				if (first == "admin")
					echo = CString("admin ***");
				else if (first == "set")
				{
					CString varName = probe.getFirstToken(' ');
					if (dksvarIsSecret(varName.s))
						echo = CString("set %s ***", varName.s);
				}
				console->add(CString(": ") + echo);
			}

			// On va g?er la commande dans la console m?e ici
			sendCommand(*m_currentText);

			m_cmdHistory.push_back(*m_currentText);
			while ((int)m_cmdHistory.size() > m_maxCmdHistorySize)
				m_cmdHistory.erase(m_cmdHistory.begin());
			m_currentText->clear(); // On l'efface ensuite
			m_cmdHistoryID = -1;
			m_visibleMsgOffset = 0;
		}

		if (m_vPos < ((gameVar.c_huge)?510:310))
		{
			m_vPos += delay * 720 * 4;
			if (m_vPos > ((gameVar.c_huge)?510:310)) m_vPos = (float)((gameVar.c_huge)?510:310);
		}

		if (dkiGetState(DIK_GRAVE) == DKI_DOWN || dkiGetState(DIK_KANJI) == DKI_DOWN)
		{
			m_isActive = false;
			m_currentText->clear();
			curRecognitionVar = 0;
			lastRecognitionVar = "";
			m_visibleMsgOffset = 0;
		}

		// On check si on n'est pas entrein d'?rire un set, l?va faloir ?rire la liste des vars
		if (strnicmp(m_currentText->s, "set ", 4) == 0 || strnicmp(m_currentText->s, "- set ", 6) == 0)
		{
			CString textCpy(m_currentText->s);
			CString token = textCpy.getFirstToken(' ');
			CString prefix;

			// Support remote admin
			if(token == "-") 
			{
				token = textCpy.getNextToken(' ');
				prefix = "- set ";
			}
			else
			{
				token = textCpy.getFirstToken(' ');
				prefix = "set ";
			}

			dksvarGetFilteredVar(token.s, recognitionVar, CONSOLE_MAX_RECOGNITION_VAR);

			if (recognitionVar[0][0])
			{
				showRecognitionVar = true;
			}
			else
			{
				showRecognitionVar = false;
			}

			// If the user backspaces, reset the tab-completion
			if(m_lastToken.len() > token.len())
			{
				lastRecognitionVar = "";
				curRecognitionVar = 0;
			}
			m_lastToken = token;

			if(dkiGetState(DIK_TAB) == DKI_DOWN) 
			{
				// If tab-completion has not yet been started, or the token has been backspaced
				// set a new recognition var
				if(lastRecognitionVar == "" || token.len() < lastRecognitionVar.len())
				{
					lastRecognitionVar = token;
				}
				// Otherwise, if the token is the last recognized var, cycle
				else if( (CString("%s", recognitionVar[0]).getFirstToken(' ') == token) == 1)
				{
					curRecognitionVar++;
					dksvarGetFilteredVar(lastRecognitionVar.s, recognitionVar, CONSOLE_MAX_RECOGNITION_VAR);

					// Restart cycle if end is reached
					if(curRecognitionVar == CONSOLE_MAX_RECOGNITION_VAR || CString("%s", recognitionVar[curRecognitionVar]) == "")
					{
						// Don't bother cycling if there is only 1 match
						if(curRecognitionVar < 2)
							lastRecognitionVar = "";
						curRecognitionVar = 0;
					}
				}
				else 
				{
					// Reset if no match
					curRecognitionVar = 0;
					lastRecognitionVar = "";
				}

				// Save the current token and replace the text
                m_lastToken = CString(recognitionVar[curRecognitionVar]).getFirstToken(' ');
				m_currentText->replaceText(prefix + CString(recognitionVar[curRecognitionVar]).getFirstToken(' ') + " ");
			}

		}
		else
		{
			showRecognitionVar = false;
		}

		if (dkiGetState(DIK_UP) == DKI_DOWN)
		{
			if (m_cmdHistoryID == -1) m_cmdHistoryID = int(m_cmdHistory.size()) - 1;
			else if (m_cmdHistoryID > 0)
				m_cmdHistoryID--;
			if (m_cmdHistoryID != -1)
				m_currentText->replaceText(m_cmdHistory[m_cmdHistoryID]);
		}

		if (dkiGetState(DIK_DOWN) == DKI_DOWN)
		{
			if (m_cmdHistoryID != -1) 
				m_cmdHistoryID++;

			if (m_cmdHistoryID >= int(m_cmdHistory.size()))
			{
				m_cmdHistoryID = -1;
				m_currentText->replaceText("");
			} 
			else if (m_cmdHistoryID != -1)	
			{
				m_currentText->replaceText(m_cmdHistory[m_cmdHistoryID]);
			}
		}

		if (dkiGetState(DIK_ESCAPE) == DKI_DOWN)
		{
			m_currentText->replaceText("");
			curRecognitionVar = 0;
			lastRecognitionVar = "";
		}

		if (dkiGetState(DIK_PGUP) == DKI_DOWN)
		{
			const std::vector<CString>& displayMessages = GetActiveMessages();
			int linesPerPage;
			if (displayMessages.size() > 0)
				linesPerPage = (int)ceil(((gameVar.c_huge)?510:310) /
					dkfGetStringHeight(24, displayMessages[0].s));
			else
				linesPerPage = 0;
			if (m_visibleMsgOffset + m_historyMod < int(displayMessages.size()) - linesPerPage)
				m_visibleMsgOffset += m_historyMod;
			else if( int(displayMessages.size()) - linesPerPage < 0)
				m_visibleMsgOffset = 0;
			else
				m_visibleMsgOffset = int(displayMessages.size()) - linesPerPage;
			//m_currentText->replaceText(CString("> %i", m_visibleMsgOffset));
		}

		if (dkiGetState(DIK_PGDN) == DKI_DOWN)
		{
			if (m_visibleMsgOffset > m_historyMod)
				m_visibleMsgOffset -= m_historyMod;
			else
				m_visibleMsgOffset = 0;
			//m_currentText->replaceText(CString("> %i", m_visibleMsgOffset));
		}
	}
	else
	{
		showRecognitionVar = false;
		m_currentText->loseFocus();
		if (m_vPos > 0)
		{
			m_vPos -= delay * 720 * 4;
			if (m_vPos < 0) m_vPos = 0;
		}

		if ((dkiGetState(DIK_GRAVE) == DKI_DOWN || dkiGetState(DIK_KANJI) == DKI_DOWN) && !locked)
		{
			m_isActive = true;
			m_currentText->clear(); // On l'efface au d?ut
		}
	}
#endif
}



//
// Pour la reseter, efface son contenu
//
void Console::reset()
{
	m_eventMessages.clear();
	m_chatMessages.clear();
}



//
// Pour initialiser la console
//
void Console::init()
{
#ifndef CONSOLE
	m_currentText = new Writting();
	m_font = dkfCreateFont(bv2::assetPath("fonts/babo"));
#endif
	if (gameVar.c_debug) add("Console created");
}



//
// Pour uniquement modifier une variable, c'est comme le set
//
void Console::svChange(CString command)
{
	// Q-S4: a server may only set sv_* variables ("set sv_name value")
	CString tokens("%s", command.s);
	CString verb = tokens.getFirstToken(' ');
	CString name = tokens.getFirstToken(' ');
	if (verb != "set" || strncmp(name.s, "sv_", 3) != 0)
	{
		add(CString("\x4> Server tried to change %s; ignored", name.s));
		return;
	}

	// On donne la job ?dksvar pour ?
	CMD_RET cr = dksvarCommand(command.s);
	if (gameVar.c_debug) // We do not output that in non-debug
	{
		if (cr == CR_NOSUCHVAR)
			add(CString("\x4> Unknown variable"));
		else if (cr == CR_INVALIDARGS)
			add(CString("\x4> Invalid arguments"));
		else if (cr == CR_NOTSUPPORTED)
			add(CString("\x4> Unknown command"));
		else
			add(CString("\x3> %s", command.s));
	}
	return;
}



//
// On output les messages dla net
//
void Console::debugBBNET(bool client,bool server)
{
/*	if(client)
	{
		char *lastError = bb_clientGetLastError(uniqueClientID);
		char *lastMessage = bb_clientGetLastMessage(uniqueClientID);

		if(lastError && stricmp(lastError,""))
		{
			add(CString("Client Error : %s",lastError));
		}

		if(lastMessage && stricmp(lastMessage,""))
		{
			add(CString("Client Message : %s",lastMessage));
		}
	}

	if(server)
	{
		char *slastError = bb_serverGetLastError();
		char *slastMessage = bb_serverGetLastMessage();

		if(slastError && stricmp(slastError,""))
		{
			add(CString("Server Error : %s",slastError));
		}

		if(slastMessage && stricmp(slastMessage,""))
		{
			add(CString("Server Message : %s",slastMessage));
		}
	}*/
}



//
// Pour envoyer une commande ?la console
//
void Console::sendCommand(CString commandLine, bool isAdmin, unsigned long bbnetID)
{
//	printf("Sending command :%s\n", commandLine.s);

	// make sure everything is setuped accordingly
#ifndef CONSOLE
	if( scene )
	{
		if( scene->introScreen )
		{
			if( scene->introScreen->showDelay > 0 )
			{
				scene->introScreen->showDelay = -1;
				scene->update( 0.033f );
			}
		}
	}
#endif
	

	commandLine.trim('\n');

	CString tokenize = commandLine;

	// On va chercher le premier token, ? va nous donner la commande
	CString command = tokenize.getFirstToken(' ');

	// Every console command (ROBO-158); an #ifdef around one says which build has it. A handler may use up `tokenize`.
	auto before = [](const std::string& a, const std::string& b)
	{ return stricmp(a.c_str(), b.c_str()) < 0; }; // `Kick` is `kick`
	std::map<std::string, std::function<void()>, decltype(before)> commands(before);
	commands["help"] = commands["?"] = [&]
	{
		std::string line;
		for (const auto& c : commands)
		{
			if (line.size() + c.first.size() > 70)
			{
				add(line.c_str());
				line.clear();
			}
			line += (line.empty() ? "" : " ") + c.first;
		}
		add(line.c_str());
	};

	// File script
	commands["execute"] = [&]
	{
		int i;
		std::string script = bv2::contentFile(std::string("main/LaunchScript/") + tokenize.s + ".cfg");
		FileIO file(CString("%s", script.c_str()), "r");
		if (file.isValid())
		{
			// Clear previous vote settings
			sendCommand("novote");

			CString line = file.getLine();

			//--- We remove the \n at the end of the string
			line.trim('\n');

			//making sure win32 and linux have the same line feed
			line.trim('\r');

			while (line != "endscript")
			{
				//--- Put the ^color code.
				int len = line.len();
				CString newText;
				for (i=0;i<len;++i)
				{
					if (line[i] == '^' && i < len - 1)
					{
						int number = line[i+1] - '0';
						switch(number)
						{
							case 1:
								newText += "\x1";
								break;
							case 2:
								newText += "\x2";
								break;
							case 3:
								newText += "\x3";
								break;
							case 4:
								newText += "\x4";
								break;
							case 5:
								newText += "\x5";
								break;
							case 6:
								newText += "\x6";
								break;
							case 7:
								newText += "\x7";
								break;
							case 8:
								newText += "\x8";
								break;
							case 9:
								newText += "\x9";
								break;
						}
						++i;
					}
					else
					{
						newText += CString("%c", line[i]);
					}
				}
				line = newText;

				for (;;)
				{
					if (strnicmp("//", line.s, 2) == 0)
						break;
					if (line.s[0] == ' ' || line.s[0] == '\0' || line.s[0] == '\n')
						break;

					//--- Send to consoles
					if(line.len() > 0)
					{
						sendCommand(line);
					}
					break;
				}
				line = file.getLine();

				//--- We remove the \n at the end of the string
				line.trim('\n');

				//making sure win32 and linux have the same line feed
				line.trim('\r');
			}
		}
	};

	// Admin request
	commands["admin"] = [&]
	{
		if (scene->server)
		{
			add(CString("\x9> You are already server"));
			return;
		}
#ifndef CONSOLE
		if (scene->client)
		{
			CString login = tokenize.getFirstToken(' ');
			CString pwd = tokenize.getFirstToken(' ');
			if (login != "" && pwd != "")
			{
				// Step 10: proofs over the server's challenge, not the user and password themselves
				net_clsv_admin_request adminRequest;
				credentials::prove(login.s, "admin user", scene->client->serverNonce, adminRequest.login);
				credentials::prove(pwd.s, "admin password", scene->client->serverNonce, adminRequest.password);
				bb_clientSend(scene->client->uniqueClientID, (char*)(&adminRequest), sizeof(net_clsv_admin_request), NET_CLSV_ADMIN_REQUEST);
			}
			else
			{
				scene->client->isAdmin = false;
				add(CString("\x9> Invalid arguments"));
			}
		}
#endif
	};

	commands["info"] = [&]
	{
		if(scene->server && scene->server->game)
		{
			add(CString("\x9[Server Info] Game Type: %d - Port: %d - Name: %s", gameVar.sv_gameType, gameVar.sv_port, gameVar.sv_gameName.s), true);
		}
	};

	// Remote admin request
	commands["remoteAdmin"] = [&]
	{
		// On join une game en cours y??!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		CString IPAddress = tokenize.getFirstToken(' ');
		int port = tokenize.getFirstToken(' ').toInt();
		if (port == 0)
			port = 3333; // Try on the regular port

#ifndef CONSOLE
		//--- The rest of the token is the user + pass :)
		scene->join(IPAddress, port/*, tokenize*/);
		m_isActive = false;
#endif
	};

	// On envoit un message console au server
	commands["-"] = [&]
	{
#ifndef CONSOLE
		if (scene->client)
		{
			if (scene->client->isAdmin)
			{
				bb_clientSend(scene->client->uniqueClientID, tokenize.s, tokenize.len() + 1, NET_SVCL_CONSOLE);
			}
			else
			{
				add(CString("\x9> You need to be admin for this command"));
			}
		}
#endif
	};

	// Le set
	commands["set"] = [&]
	{
		command = tokenize.getFirstToken(' ');

		// only set to true when changing sv_gameTimeLimit
		bool updateTimer = (command == "sv_gameTimeLimit");
		
		// only set true when changing weather effects setting
		bool reloadWeather = (command == "r_weatherEffects");

		if (strnicmp(command.s, "sv_", 3) == 0)
		{
#ifndef CONSOLE
			if (scene->server)
			{
#endif
				// Ensure password is no longer than 15 characters
				CString val = CString(commandLine);
				val.getFirstToken(' ');
				CString svar = val.getFirstToken(' ');

				if(svar == "sv_password" && val.len() > 15)
				{
					val.resize(15);
					commandLine = "set sv_password ";
					commandLine += val;
					console->add("Max password length is 15 characters, password truncated", true); // never echo a secret
				}

				// Il faut envoyer le changement de variable sur le r?eau
#ifdef CONSOLE
				// A launch script sets sv_* variables before `dedicate` creates the server.
				if (scene && scene->server)
#endif
					scene->server->sendSVChange(commandLine);

				if (command == "set sv_port")
				{
					//	bb_serverChangePort(gameVar.sv_port);
				}
#ifndef CONSOLE
			}
			else
			{
				add(CString("\x9> This command is reserved to the server"));
				return;
			}
#endif
		}

		// On check, si cest une variable touche, on va chercher sa valeur avec notre keyManager
		if (command[0] == 'k')
		{
#ifndef CONSOLE // Si console on ignore ?
			CString keyName = tokenize;
			CString keyCommand = CString("set ") + command + " " + keyManager.getKeyByName(keyName);
			dksvarCommand(keyCommand.s);
			add(CString("\x3> %s", keyCommand.s));
#endif
			return;
		}

		// On donne la job ?dksvar pour ?
		CMD_RET cr = dksvarCommand(commandLine.s);
		// The server checks fire rates too: apply the ruleset's weapon table here, as clients do on SV_CHANGE (ADR 0013)
		if (command == "sv_serverType" && scene && scene->server && scene->server->game)
			scene->server->game->UpdateProSettings();
		if (cr == CR_NOSUCHVAR)
			add(CString("\x4> Unknown variable"));
		else if (cr == CR_INVALIDARGS)
			add(CString("\x4> Invalid arguments"));
		else if (cr == CR_NOTSUPPORTED)
			add(CString("\x4> Unknown command"));
		else
			add(CString("\x3> %s", command.s));

		// Do we need to update current game time?
		if (updateTimer)
		{
			if (scene)
			{
				if (scene->server)
				{
					if (scene->server->game)
					{
						scene->server->game->gameTimeLeft = gameVar.sv_gameTimeLimit;
					}
				}
			}
#ifndef CONSOLE
		}
		else if (reloadWeather && scene && scene->client && scene->client->game && scene->client->game->map)
		{
			scene->client->game->map->reloadWeather();
#endif
		}
	};

	// Le quit
	commands["quit"] = [&]
	{
		// On quit le jeu de force !!
		dkwForceQuit();
		add(CString("\x3> Quitting application..."));
	};
#ifndef CONSOLE
	// Pour hoster une game
	commands["host"] = [&]
	{
		// On cr?le server
		scene->host(tokenize);
		m_isActive = false;
	};
	// Asks the master for the game list, like the browser's refresh button (tests/e2e master_list)
	commands["refreshgames"] = [&]
	{
		if (master)
			master->requestGames();
	};
	// Opens a main menu tab, as its button does (tests/screenshots)
	commands["menutab"] = [&]
	{
		if (!scene->mainTab)
			return;
		CMainTab* tab = scene->mainTab.get();
		const struct
		{
			const char* name;
			CControl* button;
		} tabs[] = {
			{"profile", tab->btn_profile}, {"browser", tab->btn_browser}, {"host", tab->btn_create}, {"editor", tab->btn_editor}, {"options", tab->btn_option}};
		for (const auto& t : tabs)
			if (tokenize == t.name)
			{
				tab->Click(t.button);
				return;
			}
		if (tokenize == "welcome")
		{
			tab->showTab(nullptr, tab->welcome);
			return;
		}
		// the Options sub-pages (ROBO-263)
		const char* subs[COption::SUBS] = {"controls", "video", "hud"};
		for (int i = 0; i < COption::SUBS; ++i)
			if (tokenize == subs[i])
			{
				tab->Click(tab->btn_option);
				tab->option->showSub(i);
				return;
			}
		add("\x9> usage: menutab profile|browser|host|editor|options|controls|video|hud|welcome");
	};
	// Prints a variable's value, for autotest expects (secret ones as ***)
	commands["getvar"] = [&]
	{
		add(CString("> %s %s", tokenize.s, dksvarIsSecret(tokenize.s) ? "***" : dksvarGetValue(tokenize.s).s));
	};
	// Clicks the editor's Open button or Gameplay tab, the open dialog's OK or Cancel, or picks a map in the Open list; then prints whether
	// a dialog stays open and the edited map (tests/autotest/editor-open.txt, ROBO-213)
	commands["editorclick"] = [&]
	{
		CString what = tokenize.getFirstToken(' ');
		if (what != "open" && what != "ok" && what != "cancel" && what != "pick" && what != "gameplay" && what != "corner")
		{
			add("\x9> usage: editorclick open|ok|cancel|gameplay|corner|pick <map>");
			return;
		}
		Editor2* ed = scene->editor;
		if (!ed)
			return;
		if (what == "corner")
		{
			// from the decoration tool on the map's corner to a wall tool, before the next frame: the wall tool must be off the
			// border (tests/autotest/editor-gameplay.txt, ROBO-337)
			ed->Click(ed->btn_decor);
			ed->cellCursor.set(0, 0);
			ed->Click(ed->btn_block1);
			add(CString("editorclick: wall tool on tile %i, %i", ed->cellCursor[0], ed->cellCursor[1]));
			return;
		}
		IDialog* dialog = ed->activeDialog;
		if (what == "open" && !dialog)
			ed->Click(ed->btn_open);
		else if (what == "gameplay" && !dialog)
			ed->Click(ed->btn_objects);
		else if ((what == "ok" || what == "cancel") && dialog)
			dialog->ClickButton(what == "ok");
		else if (what == "pick")
		{
			if (OpenMapDialog* open = dynamic_cast<OpenMapDialog*>(dialog))
			{
				// Selects the row as a mouse click does (CControl::update); a click that misses the rows leaves none, which OK now ignores
				CControl* list = open->lst_mapName;
				for (size_t i = 2; i < list->children.size(); ++i)
					if (list->children[i]->text == tokenize)
					{
						list->selectChild(int(i) - 2);
						open->Click(list->children[i]);
						break;
					}
			}
		}
		dialog = ed->activeDialog;
		add(CString("editorclick: dialog %s, map %s", dialog && dialog->state == StateNothing ? "open" : "closed", ed->map ? ed->map->mapName.s : "none"));
	};
	// Holds the scoreboard and hides the in-game menu, as Esc then Tab do (tests/screenshots)
	commands["scoreboard"] = [&]
	{
		if (tokenize != "0" && tokenize != "1")
		{
			add("\x9> usage: scoreboard 0|1");
			return;
		}
		if (!scene->client || !scene->client->game)
			return;
		scene->client->game->forceStats = tokenize == "1";
		if (scene->client->game->forceStats)
			scene->client->showMenu = false;
	};
	// Drives the match menu's report and rules dialogs as keys do, then prints their state (tests/autotest/report.txt, ROBO-150).
	// players <n> puts sample names in the open report; fail 1 makes the clipboard and mail app refuse; state only prints.
	// Not for a remote admin: it reaches this computer's clipboard and mail app
	commands["reportui"] = [&]
	{
		if (isAdmin)
			return;
		if (!scene->client || !scene->client->game)
			return;
		ReportScreen& screen = *scene->client->reportScreen;
		const std::string what = tokenize.getFirstToken(' ').s, value = tokenize.s;
		const std::map<std::string, report::Key> keys = {{"tab", report::KEY_NEXT}, {"backtab", report::KEY_PREVIOUS}, {"up", report::KEY_UP}, {"down", report::KEY_DOWN}, {"home", report::KEY_HOME}, {"end", report::KEY_END}, {"enter", report::KEY_ENTER}};
		const auto key = keys.find(what);
		if (what == "open" || what == "rules")
		{
			scene->client->showMenu = true;
			scene->client->openReportDialog(what == "open" ? scene->client->btn_report : scene->client->btn_rules);
		}
		else if (what == "back")
			screen.flow.back();
		else if (what == "fail")
			screen.failDesktop = value == "1";
		else if (what == "players")
		{
			report::Snapshot sample = screen.flow.snapshot;
			sample.players.clear();
			for (int i = 1; i <= std::min(std::strtol(value.c_str(), nullptr, 10), (long)MAX_PLAYER); ++i)
				sample.players.push_back(i == 3 ? "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW" : "player" + std::to_string(i));
			sample.reporter = "reporter";
			sample.time = "2026-12-31 13:59:39 UTC";
			screen.flow.openReport(sample);
		}
		else if (key != keys.end())
			screen.press(key->second);
		else if (what != "state")
		{
			add("\x9> usage: reportui state|open|rules|back|tab|backtab|up|down|home|end|enter|fail 0|1|players <n>");
			return;
		}
		const report::Flow& flow = screen.flow;
		add(CString("reportui: view %i choice %i focus %i row %i players %i status %s menu %i round %i shown %i", flow.view, flow.choice, flow.focus.control, flow.focus.row, (int)flow.snapshot.players.size(), screen.status, scene->client->showMenu, scene->client->game->roundState, screen.focusShown));
	};
	// Saves the next frame to <pref dir>/screenshots/<name>.png (tests/screenshots.py goldens)
	commands["screenshot"] = [&]
	{
		std::string name = tokenize.s;
		if (name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") != std::string::npos)
		{
			add("\x9> usage: screenshot <name> (letters, digits, - and _)");
			return;
		}
		RequestScreenGrab(bv2::userFile("screenshots/" + name + ".png"), true);
	};
	// Saves a screenshot and the match stats, as the L key does (tests/test_screenshot_keys.py)
	commands["screenshotstats"] = [&]
	{
		if (scene->client && scene->client->game)
			SaveStatsAuto();
	};
#endif
	// Pour hoster une game
	commands["dedicate"] = [&]
	{
		// If already running, only change map, since if the server recieves an 
		if(scene->server && scene->server->isRunning)
			scene->server->changeMap(tokenize);
		else
			scene->dedicate(tokenize);
	};

	// Allow command to be voted on
	commands["voteon"] = [&]
	{
		// Not case sensitive
		CString command("%s", tokenize.getFirstToken(' ').s);
		command.toLower();

		if(scene->server) 
		{
			scene->server->voteList.push_back(command);
			add(CString("\x3> %s can now be voted on", command.s), true);
		}
	};

	// Remove all commands from vote list
	commands["novote"] = [&]
	{
		if(scene->server) 
		{
			// Clear list
			std::vector<CString> temp;
			scene->server->voteList.swap(temp);

			add("\x3> All commands are no longer votable", true);
		}
	};

	// Pour ajouter une map ?la queue
	commands["addmap"] = [&]
	{
		if (scene->server)
			scene->server->addmap(tokenize);
	};

	// Lister les player et leur IP !
	commands["playerlist"] = [&]
	{
		if (scene->server)
		{
			if (scene->server->game)
			{
				for (int i=0;i<MAX_PLAYER;++i)
				{
					if (scene->server->game->players[i])
					{
						add(CString("[%02i] %s - IP:%s", i,
							scene->server->game->players[i]->name.s,
							scene->server->game->players[i]->playerIP), true);
					}
				}
			}
		}
#ifndef CONSOLE
		else if (scene->client && scene->client->game)
		{
			for (int i=0;i<MAX_PLAYER;++i)
			{
				if (scene->client->game->players[i])
				{
					// The server never sends other players' IPs: only the server console lists them
					if(scene->client->game->players[i] != scene->client->game->thisPlayer)
						add(CString("[%02i] %s", i,
							scene->client->game->players[i]->name.s));
					else
						add(CString("\x9[%02i]\x8 %s", i,
							scene->client->game->players[i]->name.s));
				}
			}
		}
#endif
	};

	// Put player on a specified team
	commands["move"] = [&]
	{
		if (scene->server)
		{
			if (scene->server->game)
			{
				int teamID = tokenize.getFirstToken(' ').toInt();
				int playerID = -1;
				if ((teamID < -1) || (teamID > 1))
				{
					add(CString("Error: team ID must be one of the following:\n    -1 for spectator, 0 for blue or 1 for red."), true);
				}
				else
				{
					for (int i = 0; i < MAX_PLAYER; ++i)
					{
						if(scene->server->game->players[i] && (textColorLess(tokenize) == textColorLess(scene->server->game->players[i]->name)))
						{
							playerID = i;
							break;
						}
					}
					if (playerID == -1)
					{
						add(CString("Error: No players were found with given name"), true);
					}
					else
					{
						scene->server->game->assignPlayerTeam(playerID, teamID, 0);
						net_clsv_svcl_team_request teamRequest = {};
						teamRequest.playerID = playerID;
						teamRequest.teamRequested = teamID;
						bb_serverSend((char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST, 0);
					}
				}
			}
		}
	};

	// Put player on a specified team
	commands["moveid"] = [&]
	{
		if (scene->server)
		{
			if (scene->server->game)
			{
				int teamID = tokenize.getFirstToken(' ').toInt();
				int playerID = tokenize.getNextToken(' ').toInt();
				if ((teamID < -1) || (teamID > 1))
				{
					add(CString("Error: team ID must be one of the following:\n    -1 for spectator, 0 for blue or 1 for red."), true);
				}
				else if ((playerID < -1) || (playerID >= MAX_PLAYER) || (playerID != -1 && !scene->server->game->players[playerID]))
				{
					add(CString("Error: Bad player ID (use playerlist command to obtain the correct ID)"), true);
				}
				else
				{
					if( playerID == -1 )
					{
						// move everyone to the selected team
						for( int i=0; i<MAX_PLAYER; i++ )
						{
							if( scene->server->game->players[i] )
							{
								if(scene->server->game->map->flagState[0] == scene->server->game->players[i]->playerID)
								{
									scene->server->game->map->flagState[0] = -1; // Le server va nous communiquer la position du flag exacte
									scene->server->game->map->flagPos[0] =  scene->server->game->players[i]->currentCF.position;
									scene->server->game->map->flagPos[0][2] = 0;
								}
								if(scene->server->game->map->flagState[1] == scene->server->game->players[i]->playerID)
								{
									scene->server->game->map->flagState[1] = -1; // Le server va nous communiquer la position du flag exacte
									scene->server->game->map->flagPos[1] =  scene->server->game->players[i]->currentCF.position;
									scene->server->game->map->flagPos[1][2] = 0;
								}
								scene->server->game->players[i]->currentCF.position.set(-999,-999,0);
								scene->server->game->assignPlayerTeam(i, teamID, 0);
								net_clsv_svcl_team_request teamRequest = {};
								teamRequest.playerID = i;
								teamRequest.teamRequested = teamID;
								bb_serverSend((char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST, 0);
							}
						}
					}
					else
					{
						// move only the specified player
						if( scene->server->game->players[playerID] )
						{
							if(scene->server->game->map->flagState[0] == scene->server->game->players[playerID]->playerID)
							{
								scene->server->game->map->flagState[0] = -1; // Le server va nous communiquer la position du flag exacte
								scene->server->game->map->flagPos[0] =  scene->server->game->players[playerID]->currentCF.position;
								scene->server->game->map->flagPos[0][2] = 0;
							}
							if(scene->server->game->map->flagState[1] == scene->server->game->players[playerID]->playerID)
							{
								scene->server->game->map->flagState[1] = -1; // Le server va nous communiquer la position du flag exacte
								scene->server->game->map->flagPos[1] =  scene->server->game->players[playerID]->currentCF.position;
								scene->server->game->map->flagPos[1][2] = 0;
							}
							scene->server->game->players[playerID]->currentCF.position.set(-999,-999,0);
						}
						scene->server->game->assignPlayerTeam(playerID, teamID, 0);
						net_clsv_svcl_team_request teamRequest = {};
						teamRequest.playerID = playerID;
						teamRequest.teamRequested = teamID;
						bb_serverSend((char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST, 0);
					}
				}
			}
		}
	};

	commands["nukeall"] = [&]
	{
		if(scene->server)
			if(scene->server->game)
				scene->server->nukeAll();
	};

	commands["nuke"] = [&]
	{
		if(scene->server)
			if(scene->server->game)
			{
				int playerID = -1;
				for (int i = 0; i < MAX_PLAYER; ++i)
				{
					if(scene->server->game->players[i] && (textColorLess(tokenize) == textColorLess(scene->server->game->players[i]->name)))
					{
						playerID = i;
						break;
					}
				}
				if (playerID == -1)
				{
					add(CString("Error: No players were found with given name"), true);
				}
				else
				{
					scene->server->nukePlayer(playerID);
				}
			}
	};

	commands["nukeid"] = [&]
	{
		if(scene->server)
			if(scene->server->game)
			{
				int playerID = tokenize.getFirstToken(' ').toInt();
				if ((playerID < -1) || (playerID >= MAX_PLAYER) || (playerID != -1 && !scene->server->game->players[playerID]))
				{
					add(CString("Error: Bad player ID (use playerlist command to obtain the correct ID)"), true);
				}
				else
				{
					if( playerID == -1 )
					{
						scene->server->nukeAll();
					}
					else
					{
						scene->server->nukePlayer(playerID);
					}
				}
			}
	};

	// Everyone spec!
	commands["allwatch"] = [&]
	{
		if (scene->server)
		{
			if (scene->server->game)
			{
				for(int playerID = 0; playerID < MAX_PLAYER; ++playerID)
				{
					if(scene->server->game->players[playerID])
					{
						scene->server->game->assignPlayerTeam(playerID, PLAYER_TEAM_SPECTATOR, 0);
						net_clsv_svcl_team_request teamRequest = {};
						teamRequest.playerID = playerID;
						teamRequest.teamRequested = PLAYER_TEAM_SPECTATOR;
						bb_serverSend((char*)&teamRequest, sizeof(net_clsv_svcl_team_request), NET_CLSV_SVCL_TEAM_REQUEST, 0);
					}
				}
			}
		}
	};

	commands["addreporturl"] = [&]
	{
		if (scene->server)
		{
			CString url = tokenize.getFirstToken(' ');
			if (url == "")
				add("\x3> Invalid arguments", true);
			else
			{
				if (std::find(scene->server->reportUploadURLs.begin(),
						scene->server->reportUploadURLs.end(),
						url.s) != scene->server->reportUploadURLs.end())\
				{
					add("\x3> URL already on list", true);
				}
				else
				{
					scene->server->reportUploadURLs.push_back(url.s);
					CString str("\x3> URL '%s' added to list", url.s);
					add(str, true);
				}
			}
		}
	};

	commands["removereporturl"] = [&]
	{
		if (scene->server)
		{
			int id = tokenize.getFirstToken(' ').toInt();
			if (id >= 0 && id < (int)scene->server->reportUploadURLs.size())
			{
				scene->server->reportUploadURLs.erase(scene->server->reportUploadURLs.begin() + id);
				add("\x3> URL removed from list", true);
			}
			else
			{
				add("\x3> Invalid URL id", true);
			}
		}
	};

	commands["removeallreporturls"] = [&]
	{
		if (scene->server)
		{
			scene->server->reportUploadURLs.clear();
			add("\x3> All report URLs removed", true);
		}
	};

	commands["listreporturls"] = [&]
	{
		if (scene->server)
		{
			CString str("\x3> %d URLs on list", (int)scene->server->reportUploadURLs.size());
			add(str, true);
			for (int i = 0; i < (int)scene->server->reportUploadURLs.size(); i++)
			{
				CString str1("\x3 %d: %s", i, scene->server->reportUploadURLs[i].c_str());
				add(str1, true);
			}
		}
	};

	// approve players to join selected or all teams
	commands["approveall"] = [&]
	{
		if (scene->server)
		{
			if (scene->server->game)
			{
				int teamid;
				CString strteamid = tokenize.getFirstToken(' ');
				if (strteamid != "")
				{
					teamid = atoi(strteamid.s);
					scene->server->game->approveAll(teamid);
				}
				else
					scene->server->game->approveAll();
			}
		}
	};

	commands["approveplayer"] = [&]
	{
		if (scene->server)
		{
			if (scene->server->game)
			{
				int id;
				CString strid = tokenize.getFirstToken(' ');
				int teamid;
				CString strteamid = tokenize.getFirstToken(' ');
				if (strid != "" && strteamid != "")
				{
					id = atoi(strid.s);
					teamid = atoi(strteamid.s);
					if (scene->server->game->approvePlayer(id, teamid) == false)
						add("\x3> Command failed", true);
				}
				else
					add("\x3> Invalid arguments, usage: approveplayer userid team", true);
			}
		}
	};

	// removes player from the list of approved players (of all teams or selected)
	// only works if player was approved to some team before
	commands["rejectplayer"] = [&]
	{
		if (scene->server)
		{
			if (scene->server->game)
			{
				CString strid = tokenize.getFirstToken(' ');
				CString strteamid = tokenize.getFirstToken(' ');
				if (strid != "")
				{
					if (strteamid == "")
						scene->server->game->rejectPlayer(atoi(strid.s));
					else
						scene->server->game->rejectPlayer(atoi(strid.s), (char)atoi(strteamid.s));
				}
				else
					add("\x3> Invalid arguments, usage: rejectplayer userid [teamid]", true);
			}
		}
	};

	// rejects all players from joining a team
	commands["rejectallplayers"] = [&]
	{
		if (scene->server)
			if (scene->server->game)
			{
				scene->server->game->rejectAllPlayers();
				sendCommand("allwatch", true);
			}
	};

	// printout of approved players
	commands["listapprovedplayers"] = [&]
	{
		if (scene->server)
		{
			if (scene->server->game)
			{
				add("\x3> Approved players:", true);
				int teams[2] = { PLAYER_TEAM_RED, PLAYER_TEAM_BLUE };
				CString strplayer;
				CString strteam;
				for (int i = 0; i < 2; i++)
				{
					strteam.set("\x3 Team %d", teams[i]);
					add(strteam, true);
					if (scene->server->game->teamApproveAll[teams[i]] == true)
						add("\x3 - All", true);
					else
					{
						const std::vector<int>& userids = scene->server->game->approvedPlayers[teams[i]];
						for (int j = 0; j < (int)userids.size(); j++)
						{
							strplayer.set("\x3 - %d", userids[j]);
							add(strplayer, true);
						}
					}
				}
			}
		}
	};

	commands["savemap"] = [&]
	{
#ifndef CONSOLE
		if (scene->client)
		{
			if (scene->client->game && scene->client->game->map && scene->client->game->mapBytesRecieved != 0)
			{
				if (scene->client->game->thisPlayer)
				{
					CString fileName = tokenize.getFirstToken(' ');
					CString path;
					if (fileName == "")
					{
						if (scene->client->game->map->mapName == "")
						{
							add("\x3> Could not save map");
							return;
						}
						fileName.set("%s.bvm", scene->client->game->map->mapName.s);
					}
					else
					{
						int id = 0;
						if (fileName.find(".bvm", id))
						{
							if (id == 0)
							{
								add("\x3> Invalid map name");
								return;
							}
							else if (id != fileName.len() - 4)
								fileName = fileName + ".bvm";
						}
						else
							fileName = fileName + ".bvm";
					}
					path.set("./main/maps/%s", fileName.s);
					FileIO file(path, "r");
					if (file.isValid())
					{
						add("\x3> Map with same name exists already");
						file.Close();
						return;
					}
					
					file.Open(path, "wb");
					if (file.isValid())
					{
						scene->client->game->mapBuffer.reset();
						file.put(scene->client->game->mapBuffer.getByteArray(scene->client->game->mapBytesRecieved),
							scene->client->game->mapBytesRecieved);
						file.Close();
						add(CString("\x3> Map saved as '%s'", fileName.s));
					}
					else
						add(CString("\x3> Error while saving map '%s'", fileName.s));
				}
			}
		}
#endif
	};

	commands["savemapforce"] = [&]
	{
#ifndef CONSOLE
		if (scene->client)
		{
			if (scene->client->game && scene->client->game->map && scene->client->game->mapBytesRecieved != 0)
			{
				if (scene->client->game->thisPlayer)
				{
					CString fileName = tokenize.getFirstToken(' ');
					CString path;
					if (fileName == "")
					{
						if (scene->client->game->map->mapName == "")
						{
							add("\x3> Could not save map");
							return;
						}
						fileName.set("%s.bvm", scene->client->game->map->mapName.s);
					}
					path.set("./main/maps/%s", fileName.s);
					FileIO file(path, "r");
					if (file.isValid())
					{
						file.Close();
						if(remove(path.s) == -1)
							add(CString("\x3> Could not delete old map '%s'", path.s));
					}
					sendCommand(CString("savemap %s", fileName.s));
				}
			}
		}
#endif
	};

	// Pour lancer un vote (? c hot)
	commands["vote"] = [&]
	{
#ifndef CONSOLE
		if (scene->client)
		{
			if (scene->client->game)
			{
				if (scene->client->game->thisPlayer)
				{
					//--- On send le token au server pour lancer le vote
					if (tokenize.len() > 79)
						tokenize.resize(79);
					net_clsv_svcl_vote_request voteRequest = {};
					snprintf(voteRequest.vote, sizeof(voteRequest.vote), "%s", tokenize.s);
					voteRequest.playerID = scene->client->game->thisPlayer->playerID;
					bb_clientSend(scene->client->uniqueClientID, (char*)(&voteRequest), sizeof(net_clsv_svcl_vote_request), NET_CLSV_SVCL_VOTE_REQUEST);
				}
			}
		}
#endif
	};

	// Pour voir la queue des map
	commands["maplist"] = [&]
	{
		if (scene->server)
		{
			for (int i=0;i<(int)scene->server->mapList.size();++i)
			{
				add(scene->server->mapList[i], false);
			}

			if(scene->server->mapList.size() == 0)
				add("\x3> No maps on list", false);
		}
#ifndef CONSOLE
		else if (scene->client)
		{
			if (scene->client->game)
			{
				if (scene->client->game->thisPlayer)
				{
					net_clsv_map_list_request maplRequest;
					maplRequest.playerID = scene->client->game->thisPlayer->playerID;
					maplRequest.all = false;
					bb_clientSend(scene->client->uniqueClientID, (char*)(&maplRequest), sizeof(net_clsv_map_list_request), NET_CLSV_MAP_LIST_REQUEST);
				}
			}
		}
#endif
	};

	commands["maplistall"] = [&]
	{
		if (scene->server)
		{
			std::vector<CString> maps;
			maps = scene->server->populateMapList(true);
			for (int i=0;i<(int)maps.size();++i)
			{
				add(maps[i], false);
			}

			if(maps.size() == 0)
				add("\x3> No maps on server", false);
		}
#ifndef CONSOLE
		else if (scene->client)
		{
			if (scene->client->game)
			{
				if (scene->client->game->thisPlayer)
				{
					net_clsv_map_list_request maplRequest;
					maplRequest.playerID = scene->client->game->thisPlayer->playerID;
					maplRequest.all = true;
					bb_clientSend(scene->client->uniqueClientID, (char*)(&maplRequest), sizeof(net_clsv_map_list_request), NET_CLSV_MAP_LIST_REQUEST);
				}
			}
		}
#endif
	};

	// Pour enlever une map du queue
	commands["removemap"] = [&]
	{
		if (scene->server)
			scene->server->removemap(tokenize);
	};

	// Pour changer la map, si on est server
	commands["changemap"] = [&]
	{
		if (scene->server)
			scene->server->changeMap(tokenize);
	};
#ifndef CONSOLE
	// Pour rejoindre une game
	commands["connect"] = [&]
	{
		// On join une game en cours y??!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		CString IPAddress = tokenize.getFirstToken(' ');
		int port = tokenize.getFirstToken(' ').toInt();
		CString password = tokenize;
		if (port == 0)
			port = 3333; // Try on the regular port
		scene->join(IPAddress, port, password);
		m_isActive = false;
	};
#endif
	// Le quit
	commands["disconnect"] = [&]
	{
		// On disconnect si c'est bien le cas
		scene->disconnect();
	};

	// Pour chatter
	commands["sayall"] = [&]
	{
		scene->sayall(tokenize);
	};

#ifdef CONSOLE
	// Say to only one person (Console only)
	commands["sayid"] = [&]
	{
		if (scene->server)
		{
			if (scene->server->game)
			{
				int playerID = tokenize.getFirstToken(' ').toInt();
				if ((0 <= playerID) && (playerID < MAX_PLAYER) && scene->server->game->players[playerID])
				{
					net_clsv_svcl_chat chat_message = {};
					chat_message.teamID = -3;// -3 == private message
					CString message ("\x08Server: %s", tokenize.s);
					if(message.len() > 49+80)
						message.resize(49+80);
					memset(chat_message.message, 0, sizeof(char) * (message.len() + 1));
					memcpy(chat_message.message, message.s, sizeof(char) * (message.len() + 1));
					bb_serverSend((char*)&chat_message, sizeof(net_clsv_svcl_chat), NET_CLSV_SVCL_CHAT, scene->server->game->players[playerID]->babonetID);
				}
				else
				{
					add(CString("Error: Bad player ID"), true);
				}
			}
		}
	};
#endif

#ifndef CONSOLE
	// Pour chatter
	commands["sayteam"] = [&]
	{
		scene->sayteam(tokenize);
	};
	// Pour modifier ou cr?r une map
	commands["edit"] = [&] // edit <map name without spaces> [width height]; the Editor tab passes names with spaces directly
	{
		CString mapName = tokenize.getFirstToken(' ');
		CString w = tokenize.getFirstToken(' ');
		CString h = tokenize.getFirstToken(' ');
		scene->edit(mapName, w.isNull() ? 0 : w.toInt(), h.isNull() ? 0 : h.toInt());
		m_isActive = false;
	};
#endif


#ifdef CONSOLE

	// output to console infos about a player
	commands["playerinfo"] = [&]
	{
		int playerId = tokenize.toInt();
		if (playerId >= 0 && playerId < MAX_PLAYER)
		{
			if( scene->server->game->players[playerId] )
			{
				CString strInfo = "Player ";
				strInfo += playerId;
				strInfo += " WeaponID:";
				strInfo += (scene->server->game->players[playerId]->weapon ? scene->server->game->players[playerId]->weapon->weaponID : -1);
				strInfo += " SecondaryID:";
				strInfo += (scene->server->game->players[playerId]->meleeWeapon ? scene->server->game->players[playerId]->meleeWeapon->weaponID : -1);
				strInfo += " TeamID:";
				strInfo += scene->server->game->players[playerId]->teamID;
				strInfo += " Position:";
				strInfo += scene->server->game->players[playerId]->currentCF.position.x();
				strInfo += ",";
				strInfo += scene->server->game->players[playerId]->currentCF.position.y();
				add( strInfo );
			}
			else
			{
				add("that player id is not valid");
			}
		}
		else
		{
			add("that player id is not valid");
		}
	};

	// output to console infos about a player
	commands["playersinfo"] = [&]
	{
		for( int i=0; i<MAX_PLAYER; i++ )
		{
			if( scene->server->game->players[i] )
			{
				CString strInfo = "Player ";
				strInfo += i;
				strInfo += " WeaponID:";
				strInfo += (scene->server->game->players[i]->weapon ? scene->server->game->players[i]->weapon->weaponID : -1);
				strInfo += " SecondaryID:";
				strInfo += (scene->server->game->players[i]->meleeWeapon ? scene->server->game->players[i]->meleeWeapon->weaponID : -1);
				strInfo += " TeamID:";
				strInfo += scene->server->game->players[i]->teamID;
				strInfo += " Position:";
				strInfo += scene->server->game->players[i]->currentCF.position.x();
				strInfo += ",";
				strInfo += scene->server->game->players[i]->currentCF.position.y();
				add( strInfo );
			}
		}
	};

	commands["forceplayerspawn"] = [&]
	{
		CString strID = tokenize.getFirstToken(' ');
		int playerid = strID.toInt();
		if (playerid >= 0 && playerid < MAX_PLAYER)
		{
			if( scene->server->game->players[playerid] )
			{

				CString strX = tokenize.getFirstToken(' ');
				CString strY = tokenize.getFirstToken(' ');
				float newX = strX.toFloat();
				float newY = strY.toFloat();

				CString newWeapon = tokenize.getFirstToken(' ');
				int newWeaponId = scene->server->game->players[playerid]->weapon ? scene->server->game->players[playerid]->weapon->weaponID : 0;
				if( newWeapon.len() > 0 )
				{
					newWeaponId = newWeapon.toInt();
					scene->server->game->players[playerid]->nextSpawnWeapon = newWeaponId;
				}

				CString newSecondary = tokenize.getFirstToken(' ');
				int newSecondaryId = scene->server->game->players[playerid]->meleeWeapon ? scene->server->game->players[playerid]->meleeWeapon->weaponID : 10;
				if( newSecondary.len() > 0 )
				{
					newSecondaryId = newSecondary.toInt();
					scene->server->game->players[playerid]->nextMeleeWeapon = newSecondaryId;
				}

				scene->server->game->players[playerid]->spawn( CVector3f( newX, newY, 0 ) );

				net_svcl_player_spawn playerSpawn = {};
				snprintf(playerSpawn.skin, sizeof(playerSpawn.skin), "%s", scene->server->game->players[playerid]->skin.s);
				for (int c = 0; c < 3; ++c)
				{
					playerSpawn.blueDecal[c] = (uint8_t)(scene->server->game->players[playerid]->blueDecal[c] * 255.0f);
					playerSpawn.greenDecal[c] = (uint8_t)(scene->server->game->players[playerid]->greenDecal[c] * 255.0f);
					playerSpawn.redDecal[c] = (uint8_t)(scene->server->game->players[playerid]->redDecal[c] * 255.0f);
				}
				playerSpawn.weaponID = newWeaponId;
				playerSpawn.meleeID = newSecondaryId;
				playerSpawn.playerID = scene->server->game->players[playerid]->playerID;
				playerSpawn.position[0] = (short)(newX*10);
				playerSpawn.position[1] = (short)(newY*10);
				playerSpawn.position[2] = (short)(scene->server->game->players[playerid]->currentCF.position[2]*10);
				bb_serverSend((char*)&playerSpawn, sizeof(net_svcl_player_spawn), NET_SVCL_PLAYER_SPAWN, 0);
			}
		}
	};

	commands["blueTeamScore"] = [&]
	{
		int playerId = tokenize.toInt();
		if (playerId >= 0 && playerId < MAX_PLAYER)
		{
			if( scene->server->game->players[playerId] )
			{
				scene->server->game->map->flagState[1] = -2;

				// On le dis au autres
				net_svcl_change_flag_state flagState = {};
				flagState.flagID = 1;
				flagState.newFlagState = -3;
				flagState.playerID = playerId;
				bb_serverSend((char*)&flagState, sizeof(net_svcl_change_flag_state), NET_SVCL_CHANGE_FLAG_STATE, 0);
				flagState.newFlagState = -2;
				bb_serverSend((char*)&flagState, sizeof(net_svcl_change_flag_state), NET_SVCL_CHANGE_FLAG_STATE, 0);

				//CString message("\x03> \x01%s \x08scores for the Blue team! ID:", scene->server->game->players[playerId]->name.s,playerId);
				//console->add(message);
				scene->server->game->players[playerId]->score++;
				scene->server->game->blueWin++;
				scene->server->game->blueScore = scene->server->game->blueWin;
			}
		}
	};

	commands["redTeamScore"] = [&]
	{
		int playerId = tokenize.toInt();
		if (playerId >= 0 && playerId < MAX_PLAYER)
		{
			if( scene->server->game->players[playerId] )
			{
				scene->server->game->map->flagState[0] = -2;

				// On le dis au autres
				net_svcl_change_flag_state flagState = {};
				flagState.flagID = 0;
				flagState.newFlagState = -3;
				flagState.playerID = playerId;
				bb_serverSend((char*)&flagState, sizeof(net_svcl_change_flag_state), NET_SVCL_CHANGE_FLAG_STATE, 0);
				flagState.newFlagState = -2;
				bb_serverSend((char*)&flagState, sizeof(net_svcl_change_flag_state), NET_SVCL_CHANGE_FLAG_STATE, 0);

				//CString message("\x03> \x01%s \x08scores for the Red team! ID:%i", scene->server->game->players[playerId]->name.s,playerId);
				//console->add(message);
				scene->server->game->players[playerId]->score++;
				scene->server->game->redWin++;
				scene->server->game->redScore = scene->server->game->redWin;
			}
		}
	};

	commands["redFlagReturn"] = [&]
	{
		int playerId = tokenize.toInt();
		if (playerId >= 0 && playerId < MAX_PLAYER)
		{
			if( scene->server->game->players[playerId] )
			{
				scene->server->game->map->flagState[1] = -2;

				// On le dis au autres
				net_svcl_change_flag_state flagState = {};
				flagState.flagID = 1;
				flagState.newFlagState = -1;
				flagState.playerID = playerId;
				bb_serverSend((char*)&flagState, sizeof(net_svcl_change_flag_state), NET_SVCL_CHANGE_FLAG_STATE, 0);
				flagState.newFlagState = -2;
				bb_serverSend((char*)&flagState, sizeof(net_svcl_change_flag_state), NET_SVCL_CHANGE_FLAG_STATE, 0);

				//CString message("\x03> \x01%s \x08 returned the blue flag ID:%i", scene->server->game->players[playerId]->name.s,playerId);
				//console->add(message);
				//scene->server->game->players[playerId]->score++;
				//scene->server->game->redWin++;
				//scene->server->game->redScore = scene->server->game->blueWin;
			}
		}
	};

	commands["blueFlagReturn"] = [&]
	{
		int playerId = tokenize.toInt();
		if (playerId >= 0 && playerId < MAX_PLAYER)
		{
			if( scene->server->game->players[playerId] )
			{
				scene->server->game->map->flagState[0] = -2;

				// On le dis au autres
				net_svcl_change_flag_state flagState = {};
				flagState.flagID = 0;
				flagState.newFlagState = -1;
				flagState.playerID = playerId;
				bb_serverSend((char*)&flagState, sizeof(net_svcl_change_flag_state), NET_SVCL_CHANGE_FLAG_STATE, 0);
				flagState.newFlagState = -2;
				bb_serverSend((char*)&flagState, sizeof(net_svcl_change_flag_state), NET_SVCL_CHANGE_FLAG_STATE, 0);

				//CString message("\x03> \x01%s \x08 returned the blue flag ID:%i", scene->server->game->players[playerId]->name.s,playerId);
				//console->add(message);
				//scene->server->game->players[playerId]->score++;
				//scene->server->game->redWin++;
				//scene->server->game->redScore = scene->server->game->blueWin;
			}
		}
	};

	commands["mapinfos"] = [&]
	{
		if (!scene)
			return;
		if (!scene->server)
			return;
		if (!scene->server->game)
			return;
		if (!scene->server->game->map)
			return;

		// list all map infos we have
		CString str = "Map Infos, name:";
		str += scene->server->game->map->mapName;
		str += " size:";
		str += scene->server->game->map->size.x();
		str += ",";
		str += scene->server->game->map->size.y();
		str += " nbSpawn:";
		str += (int)scene->server->game->map->dm_spawns.size();

		add( str );

		// list spawn points
		for( unsigned int i=0; i<scene->server->game->map->dm_spawns.size(); i++ )
		{
			str = "Spawn ";
			str += (int)i;
			str += ":";
			str += scene->server->game->map->dm_spawns[i].x();
			str += ",";
			str += scene->server->game->map->dm_spawns[i].y();
			add( str );
		}
	};

	commands["listbluespawns"] = [&]
	{
		if (!scene)
			return;
		if (!scene->server)
			return;
		if (!scene->server->game)
			return;
		if (!scene->server->game->map)
			return;

		// list all map infos we have
		CString str;

		// list blue spawn points
		for( unsigned int i=0; i<scene->server->game->map->blue_spawns.size(); i++ )
		{
			str = "Blue Spawn #";
			str += (int)i;
			str += ":";
			str += scene->server->game->map->blue_spawns[i].x();
			str += ",";
			str += scene->server->game->map->blue_spawns[i].y();
			add( str );
		}
	};

	commands["listredspawns"] = [&]
	{
		if (!scene)
			return;
		if (!scene->server)
			return;
		if (!scene->server->game)
			return;
		if (!scene->server->game->map)
			return;

		// list all map infos we have
		CString str;

		// list blue spawn points
		for( unsigned int i=0; i<scene->server->game->map->red_spawns.size(); i++ )
		{
			str = "Red Spawn #";
			str += (int)i;
			str += ":";
			str += scene->server->game->map->red_spawns[i].x();
			str += ",";
			str += scene->server->game->map->red_spawns[i].y();
			add( str );
		}
	};

#endif


#ifndef CONSOLE
	commands["rebuildmap"] = [&]
	{
		if(scene && scene->client && scene->client->game && scene->client->game->map)
		{
			scene->client->game->map->buildAll();
		}
	};
#endif

	// Pour carr?ent restarter toute la patente
	commands["restart"] = [&]
	{
		ZEVEN_SAFE_DELETE(scene);
		scene = new Scene();
	};

	// KICK UN CRISS DE CHEATEUX ?MARDE
	commands["kick"] = [&]
	{
		scene->kick(tokenize);
	};

	// KICK LE CHEATER PAR PLAYER ID
	commands["kickid"] = [&]
	{
		int playerID = tokenize.toInt();
		if (playerID >= 0 && playerID < MAX_PLAYER)
		{
			scene->kick(playerID);
		}
	};

	// List bans
	commands["banlist"] = [&]
	{
		if (scene->server)
		{
			for (int i=0;i<(int)scene->server->bans.entries().size();++i)
			{
				add(CString("[%02i] %s \x8- %s", i,
					scene->server->bans.entries()[i].name.c_str(),
					scene->server->bans.entries()[i].ip.c_str()), true);
			}
		}
	};

	// Ban by name
	commands["ban"] = [&]
	{
		scene->ban(tokenize);
	};

	// Ban by IP
	commands["banip"] = [&]
	{
		scene->banIP(tokenize);
	};

	// Ban by player ID
	commands["banid"] = [&]
	{
		int playerID = tokenize.toInt();
		if (playerID >= 0 && playerID < MAX_PLAYER)
		{
			scene->ban(playerID);
		}
	};

	// Unban
	commands["unban"] = [&]
	{
		unsigned int banID = tokenize.toInt();
		if (scene->server)
		{
			if(banID >= 0 && banID < scene->server->bans.entries().size())
				scene->unban(banID);
		}
	};

	// List Cached players
	commands["cachelist"] = [&]
	{
		if (scene->server)
		{
			for (int i=0;i<50;i++)
			{
				if( scene->server->CachedPlayers[i].Valid )
				{
					//if a parameter was entered after the list, onlyshow those who fits
					if( tokenize != "" )
					{
						tokenize.toLower();
						CString name( scene->server->CachedPlayers[i].NickName );
						name.toLower();

						if( strstr( name.s , tokenize.s ) )
						{
							add(CString("[%02i] %s \x8- %s", i,
								scene->server->CachedPlayers[i].NickName,
								scene->server->CachedPlayers[i].IP),
								true);
						}
						else if( strstr( scene->server->CachedPlayers[i].IP , tokenize.s ) )
						{
							add(CString("[%02i] %s \x8- %s", i,
								scene->server->CachedPlayers[i].NickName,
								scene->server->CachedPlayers[i].IP),
								true);
						}
					}
					else
					{
						add(CString("[%02i] %s \x8- %s", i,
							scene->server->CachedPlayers[i].NickName,
							scene->server->CachedPlayers[i].IP),
							true);
					}
				}
			}
		}
	};

	// ban a cached player
	// parameter are : password Id DurationInDays( 0 = unlimited ban )
	commands["cacheban"] = [&]
	{
		if (scene->server)
		{
			CString strPass = tokenize.getFirstToken(' '); // the master checks an HMAC keyed by it (BV2_MASTER_BAN_PASS)
			CString strID = tokenize.getFirstToken(' ');
			if( strID == "" )
			{
				return;
			}

			int ID = strID.toInt();
			if( ID >= 50 || ID < 0 || !scene->server->CachedPlayers[ID].Valid )
			{
				return;
			}

			CString strDuration = tokenize.getFirstToken(' ');
            int duration = 0;
			if( strDuration != "" )
			{
				duration = strDuration.toInt();
				if (duration < 0)
					duration = 1;
			}

			stCacheBan cb = {};
			cb.Duration		=	duration;
			cb.ID			=	ID;
			snprintf(cb.IP, sizeof(cb.IP), "%s", scene->server->CachedPlayers[ID].IP);
			snprintf(cb.Nick, sizeof(cb.Nick), "%s", scene->server->CachedPlayers[ID].NickName);
			signForMaster( cb, strPass.s );
			
			// we have everything, tell the master server to ban him!
			master->sendPacket( (char*)&cb , sizeof(stCacheBan) , CACHE_BAN );

		}
	};

	// see who was cachebanned by the master server
	// parameter is a filter if we want to only list those containing some characters in the nick name
	commands["cachebanned"] = [&]
	{
		if (scene->server)
		{
			CString strFilter = tokenize.getFirstToken(' ');
			stCacheList cl = {};
			snprintf(cl.Filter, sizeof(cl.Filter), "%s", strFilter.s);

			// we have everything, tell the master server to send us the cachebanned
			master->sendPacket( (char*)&cl , sizeof(stCacheList) , CACHE_BAN_LIST );

		}
	};

	// unban someone from master server
	// parameter is the pass + ID of the guy
	commands["cacheunban"] = [&]
	{
		if (scene->server)
		{
			CString strPass = tokenize.getFirstToken(' ');
			if( strPass == "" )
			{
				return;
			}

			CString strID = tokenize.getFirstToken(' ');
			if( strID == "" )
			{
				return;
			}
			short ID = strID.toInt();

			stCacheUnban cu = {};
			cu.ID	=	ID;
			signForMaster( cu, strPass.s );
			
			// we have everything, tell the master server to unban this guy
			master->sendPacket( (char*)&cu , sizeof(stCacheUnban) , CACHE_UNBAN );

		}
	};

	// tell master to send us cache list of remote server (no need to have admin on that server)
	commands["cachelistremote"] = [&]
	{
		if (scene->server && bbnetID != -1)
		{
			CString serverIP = tokenize.getFirstToken(' ');
			CString serverPort = tokenize.getFirstToken(' ');
			CString strFilter = tokenize.getFirstToken(' ');
			add(CString("req from %lu ", bbnetID)); // R19: bbnetID is unsigned long
			master->requestRemoteCacheList(strFilter, serverIP, serverPort, bbnetID);
			return;
		}
	};

	// ban remotely cached player (id from the result of last cachelistremote call)
	// parameter are : password Id DurationInDays( 0 = unlimited ban )
	commands["cachebanremote"] = [&]
	{
		if (scene->server)
		{
			CString strPass = tokenize.getFirstToken(' ');
			if (strPass == "")
				return;

			CString strID = tokenize.getFirstToken(' ');
			if (strID == "")
				return;
			int ID = strID.toInt();
			if( ID >= 50 || ID < 0 || !master->CachedPlayersRemote[ID].Valid )
			{
				add("\x3> Invalid ID of player");
				return;
			}

			CString strDuration = tokenize.getFirstToken(' ');
			int duration = 0;
			if( strDuration != "" )
			{
				duration = strDuration.toInt();
				if (duration < 0)
					duration = 1;
			}

			stCacheBan cb = {};
			cb.Duration		=	duration;
			cb.ID			=	ID;
			snprintf(cb.IP, sizeof(cb.IP), "%s", master->CachedPlayersRemote[ID].IP);
			snprintf(cb.Nick, sizeof(cb.Nick), "%s", master->CachedPlayersRemote[ID].NickName);
			signForMaster( cb, strPass.s );
			
			// we have everything, tell the master server to ban him!
			master->sendPacket( (char*)&cb , sizeof(stCacheBan) , CACHE_BAN );
			return;
		}
	};

#if !defined(NDEBUG) && !defined(CONSOLE)
	// Debug build only: crashes the client so it leaves a crash report in the pref dir (ROBO-186, ADR 0048)
	commands["crash"] = [&]
	{
		crashreport::forceCrash();
	};
#endif

#ifdef _DEBUG
#ifndef CONSOLE
	commands["status"] = [&]
	{
		int i = tokenize.getFirstToken(' ').toInt();
		if(i >= 0 && i <= 3)
			status->set(i);
	};
#	endif
#endif

	auto found = commands.find(command.s);
	if (found != commands.end())
	{
		found->second();
		return;
	}

	add(CString("\x3> Unkown command : \"%s\"", command.s));
	add(CString("\x3> Type \"?\" for commands list", command.s));
	return;
}

void Console::SetDisplayEvents(bool b)
{
	if (displayEvents != b)
	{
		displayEvents = b;
		m_visibleMsgOffset = 0;
	}
}

const std::vector<CString>& Console::GetActiveMessages()
{
	if (displayEvents == true)
		return m_eventMessages;
	else
		return m_chatMessages;
}

