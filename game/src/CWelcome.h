// S01 Welcome (ROBO-263): how to play and the game modes, shown once on the first run (cl_welcomeShown).
#ifndef CONSOLE
#	pragma once

#	include "CPanel.h"

class CWelcome : public CPanel
{
public:
	CControl* btn_start;

	CWelcome(CControl* parent, CControl* alignTo);
	void Click(CControl* control) override;
	void Paint(CControl* control) override;
};

#endif
