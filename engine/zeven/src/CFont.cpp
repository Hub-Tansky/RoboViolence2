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

/* TCE (c) All rights reserved */


#include "CFont.h"
#include "draw.h"
#include "dkf_ttf.h"
#include "FontCodes.h"

//
// Constructeur / Destructeur
//
CFont::CFont()
{
	nbInstance = 1;
	textureID = 0;
	fontID = 0;
	for (int i = 0; i < 256; i++)
	{
		finalCaracKerning[i] = 0;
	}
}

CFont::~CFont()
{
	dktDeleteTexture(&textureID);
}

//
// ROBO-238: a TrueType font, baked to an atlas whose glyphs are one line high
//
int CFont::loadTTFFile(char* ttfFile)
{
	bv2::BakedFont baked;
	if (!bv2::bakeTtfFile(ttfFile, 64, baked, !naturalWidth))
		return 0;
	// ROBO-305: trilinear with a slight sharpening bias, so 14 to 24 px text blends two mip levels instead of snapping
	// to a soft one
	textureID = dktCreateEmptyTexture(baked.atlasSize, baked.atlasSize, 4, DKT_FILTER_TRILINEAR);
	dktCreateTextureFromBuffer(&textureID, baked.rgba.data(), baked.atlasSize, baked.atlasSize, 4, DKT_FILTER_TRILINEAR);
	glBindTexture(GL_TEXTURE_2D, textureID);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, -0.5f);
	ascent = baked.ascent;
	em = baked.em;
	for (int c = 0; c < 256; ++c)
	{
		characterProp[c].u1 = baked.glyphs[c].u1;
		characterProp[c].v1 = baked.glyphs[c].v1;
		characterProp[c].u2 = baked.glyphs[c].u2;
		characterProp[c].v2 = baked.glyphs[c].v2;
		characterProp[c].w = baked.glyphs[c].w;
		finalCaracKerning[c] = baked.glyphs[c].w;
	}
	return (int)textureID;
}

//
// Signifie que l'on vient de créer l'objet font
//
int CFont::create(CString filename)
{
	if (strnicmp(&(filename.s[strlen(filename.s) - 3]), "TTF", 3) == 0)
	{
		return loadTTFFile(filename.s);
	}

	return 0;
}

//
// On imprime le text à l'écran en utilisant cette police
//
void CFont::printText(float size, float x, float y, float z, char* text)
{
	// Bytes 1 to 9 set the colour, 10 starts a new line
	static const float COLORS[10][3] = {{}, {.25f, .25f, 1}, {.25f, 1, .25f}, {.25f, 1, 1}, {1, .25f, .25f}, {1, .25f, 1}, {1, .7f, 0}, {.5f, .5f, .5f}, {1, 1, 1}, {1, 1, 0}};

	glPushMatrix();
	glTranslatef(x, y, z);
	glScalef(size, size, size);
	glPushAttrib(GL_CURRENT_BIT | GL_ENABLE_BIT | GL_TEXTURE_BIT);
	glBindTexture(GL_TEXTURE_2D, textureID);
	glEnable(GL_TEXTURE_2D);

	float left = 0, top = 0;
	draw::begin(draw::QUADS);
	for (const char* s = text; *s; ++s)
	{
		const unsigned char c = (unsigned char)*s;
		if (c >= bv2::FONT_FIRST_BYTE)
		{
			const typ_characterProp& glyph = characterProp[c];
			draw::texCoord(glyph.u1, glyph.v1);
			draw::vertex(left, top);
			draw::texCoord(glyph.u1, glyph.v2);
			draw::vertex(left, top + 1);
			draw::texCoord(glyph.u2, glyph.v2);
			draw::vertex(left + glyph.w, top + 1);
			draw::texCoord(glyph.u2, glyph.v1);
			draw::vertex(left + glyph.w, top);
			left += glyph.w;
		}
		else if (c == 10)
		{
			left = 0;
			top += 1;
		}
		else if (c < 10)
		{
			// The letters before the first colour byte keep the caller's colour, so the new one starts a new block
			draw::end();
			draw::begin(draw::QUADS);
			draw::color(COLORS[c][0], COLORS[c][1], COLORS[c][2]);
		}
	}
	draw::end();

	glPopAttrib();
	glPopMatrix();
}
