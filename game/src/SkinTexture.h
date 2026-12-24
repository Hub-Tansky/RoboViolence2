// The OpenGL texture of one ball's skin (ROBO-258, ADR ROBO-258), for the game (Player) and the Appearance preview
// (CUserLogin)
#ifndef BV2_SKIN_TEXTURE_H
#define BV2_SKIN_TEXTURE_H

#include "CString.h"
#include "CVector.h"

namespace bv2
{
	// Paints skin `name` into *texture (replacing it). Its mask takes maskColour (0..1): the team colour, or the player's
	// layer 1 colour outside team games. Without the art pack (--placeholders, not downloaded yet) the whole ball is
	// maskColour.
	void paintSkinTexture(unsigned int* texture, const CString& name, const CColor3f& maskColour);
}

#endif
