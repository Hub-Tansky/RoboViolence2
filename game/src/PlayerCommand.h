// What a player asks for in one frame (ROBO-012): the client fills it from the keyboard, mouse or controller, a test
// from a script. The rules read this, never an input device.
#pragma once
#include "CVector.h"

struct PlayerCommand
{
	CVector3f move = CVector3f(0, 0, 0); // on the map's axes, each direction 1 at full speed
	CVector3f aim = CVector3f(0, 0, 0); // point on the map
	bool shoot = false; // held
	bool shootPressed = false; // went down this frame, as the last three below
	bool melee = false; // held
	bool throwGrenade = false;
	bool throwMolotov = false;
	bool pickUp = false;
};
