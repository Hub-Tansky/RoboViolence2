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
#include "dkf_ttf.h"
#include "FontCodes.h"

//
// Constructeur / Destructeur
//
CFont::CFont()
{
	nbInstance = 1;
	textureID = 0;
	baseFont = 0;
	fontID = 0;
	for (int i = 0; i < 256; i++)
	{
		finalCaracKerning[i] = 0;
	}
}

CFont::~CFont()
{
	destroy();
	dktDeleteTexture(&textureID);
}



//
// On détruir la police et la réinit
//
void CFont::destroy()
{
	if (baseFont)
		glDeleteLists(baseFont, 256); // reloadIt makes 256
	baseFont = 0;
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
// On la construit :
// On construit la display list à l'aide des propriétées de chaque lettre
//
void CFont::reloadIt()
{
	// On détruit l'encien avant
	destroy();

	// On génère 256 display list pour stocker tout les caractères
	baseFont = glGenLists(256);

	// Bytes 32-255 (ROBO-238: 160-255 are FontCodes.h letters)
	int i = 0;
	while (i < bv2::FONT_BYTE_COUNT)
	{
		// Ensuite on crée notre display list pour ce caractère
		glNewList(baseFont + i + 32 /* on commence au charatère 32, "Space" */, GL_COMPILE);

		// On dessine un quad de 16x16 avec la lettre affiché dedans
		glBegin(GL_QUADS);
		glTexCoord2f(characterProp[i + 32].u1, characterProp[i + 32].v1);
		glVertex2f(0, 0);

		glTexCoord2f(characterProp[i + 32].u1, characterProp[i + 32].v2);
		glVertex2f(0, 1);

		glTexCoord2f(characterProp[i + 32].u2, characterProp[i + 32].v2);
		glVertex2f(characterProp[i + 32].w, 1);

		glTexCoord2f(characterProp[i + 32].u2, characterProp[i + 32].v1);
		glVertex2f(characterProp[i + 32].w, 0);
		glEnd();

		// On le déplace de 10 pour prévoir l'espace entre deux lettres
		glTranslatef(characterProp[i + 32].w, 0, 0);
		glEndList();

		// On incrémente pour le charactère suivant
		i++;
	}

	// On cré les charatères spéciaux (le enter)
	glNewList(baseFont + 1, GL_COMPILE);
	glColor3f(.25f, .25f, 1);
	glEndList();
	glNewList(baseFont + 2, GL_COMPILE);
	glColor3f(.25f, 1, .25f);
	glEndList();
	glNewList(baseFont + 3, GL_COMPILE);
	glColor3f(.25f, 1, 1);
	glEndList();
	glNewList(baseFont + 4, GL_COMPILE);
	glColor3f(1, .25f, .25f);
	glEndList();
	glNewList(baseFont + 5, GL_COMPILE);
	glColor3f(1, .25f, 1);
	glEndList();
	glNewList(baseFont + 6, GL_COMPILE);
	glColor3f(1, .7f, 0);
	glEndList();
	glNewList(baseFont + 7, GL_COMPILE);
	glColor3f(.5f, .5f, .5f);
	glEndList();
	glNewList(baseFont + 8, GL_COMPILE);
	glColor3f(1, 1, 1);
	glEndList();
	glNewList(baseFont + 9, GL_COMPILE);
	glColor3f(1, 1, 0);
	glEndList();
	glNewList(baseFont + 10, GL_COMPILE);
	glPopMatrix();
	glTranslatef(0, 1, 0);
	glPushMatrix();
	glEndList();
}



//
// On imprime le text à l'écran en utilisant cette police
//
void CFont::printText(float size, float x, float y, float z, char *text)
{
	glPushMatrix();
		glTranslatef(x,y,z);
		glScalef(size,size,size);
		glPushMatrix();
			// On dessine ici la chaine avec CallLists
			glPushAttrib(GL_CURRENT_BIT | GL_ENABLE_BIT | GL_LIST_BIT | GL_TEXTURE_BIT);
				glBindTexture(GL_TEXTURE_2D, textureID);
				glEnable(GL_TEXTURE_2D);
				glListBase(baseFont);
				glCallLists(GLsizei(strlen(text)), GL_UNSIGNED_BYTE, text);
			glPopAttrib();
		glPopMatrix();
	glPopMatrix();
}
