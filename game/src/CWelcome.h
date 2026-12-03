// S01 Welcome (ROBO-263): how to play and the game modes, shown on the first 3 runs (cl_welcomeRuns).
#pragma once

#	include "CPanel.h"

class CWelcome : public CPanel
{
public:
	CControl* btn_start;

	CWelcome(CControl* parent, CControl* alignTo);
	void Click(CControl* control) override;
	void Paint(CControl* control) override;
};
