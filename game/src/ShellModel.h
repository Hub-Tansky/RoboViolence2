// The ball bodies v2 (ROBO-465): a shell's model that rolls with the ball, and the aimed gun mount beside it
#ifndef BV2_SHELL_MODEL_H
#define BV2_SHELL_MODEL_H

#include "Skins.h"

namespace bv2
{
	// Draws shell with this radius around the origin; false when no pack has its model. Models load on first use.
	bool drawShell(const skins::Shell& shell, skins::Finish finish, float radius);

	// Draws the gun weaponID on its mount, the grip in this colour (0..1), in DKO units as the gun's own model; false
	// when the weapon has no mount or no pack has it
	bool drawMount(int weaponID, const float grip[3]);

	void releaseShellModels();
}

#endif
