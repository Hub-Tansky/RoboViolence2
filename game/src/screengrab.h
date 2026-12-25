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

#ifndef SCREEN_GRAB__H__
#define SCREEN_GRAB__H__

#include <string>

// P and L keys: the next frame as RoboViolence_<local time>.png, L also the match stats as .txt (bv2::saveScreenshot, ROBO-398)
void SaveScreenGrabAuto();
void SaveStatsAuto();
// Every screenshot is the next frame, read from the back buffer before it is shown (main.cpp calls SaveRequestedScreenGrab before the swap)
// texts: also save the frame's kit texts to <filename without .png>.texts.tsv (ui::kit text trace, ROBO-318)
void RequestScreenGrab(const std::string& filename, bool texts = false);
void SaveRequestedScreenGrab();
// Waits for the P and L key grabs that workers are still writing; call before the console goes
void FinishScreenGrabs();

#endif
