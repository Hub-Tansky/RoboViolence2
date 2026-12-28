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

#include "Helper.h"


//
// Pour enlever la couleur d'un message, pour le shadow par exemple
//
CString textColorLess(const CString & text)
{
	std::string result;

	for (int i=0;i<text.len();++i)
	{
		char c = text[i];
		if ((unsigned char)c >= '\x10' || (unsigned char)c == '\n')
		{
			result += c;
		}
	}

	return CString(result.c_str());
}


#ifndef CONSOLE
bool enableShadow = true;

//
// Pour �rire du texte centr�
//
void printCenterText(float x, float y, float size, const CString & text)
{

	float width = dkfGetStringWidth(size, text.s);

	if ((enableShadow) && (gameVar.r_simpleText != true))
	{
		int shadowDis = (size > 32) ? 2 : 1;
		float curColor[4];

		glGetFloatv(GL_CURRENT_COLOR, curColor);
		glPushAttrib(GL_CURRENT_BIT);
			glColor4f(0,0,0, curColor[3]);
			dkfPrint(size,x-width/2+shadowDis,y+shadowDis,0,textColorLess(text).s);
		glPopAttrib();
		glColor4fv(curColor);
	}
	dkfPrint(size,x-width/2,y,0,text.s);
}

void printLeftText(float x, float y, float size, const CString & text)
{

	
	if ((enableShadow) && (gameVar.r_simpleText != true))
	{
		int shadowDis = (size > 32) ? 2 : 1;
		float curColor[4];


		glGetFloatv(GL_CURRENT_COLOR, curColor);
		glPushAttrib(GL_CURRENT_BIT);
			glColor4f(0,0,0, curColor[3]);
			dkfPrint(size,x/*+shadowDis*/,y+1,0,textColorLess(text).s);
		glPopAttrib();
		glColor4fv(curColor);
	}
	dkfPrint(size,x,y,0,text.s);
}

void printRightText(float x, float y, float size, const CString & text)
{
	
	float width = dkfGetStringWidth(size, text.s);
	
	
	if ((enableShadow) && (gameVar.r_simpleText != true))
	{
		float curColor[4];
		int shadowDis = (size > 32) ? 2 : 1;

		glGetFloatv(GL_CURRENT_COLOR, curColor);
		glPushAttrib(GL_CURRENT_BIT);
			glColor4f(0,0,0, curColor[3]);
			dkfPrint(size,x-width+shadowDis,y+shadowDis,0,textColorLess(text).s);
		glPopAttrib();
		glColor4fv(curColor);
	}
	
	dkfPrint(size,x-width,y,0,text.s);
}



//
// Pour afficher un quad truc simple de meme
//
void renderTexturedQuad(int x, int y, int w, int h, unsigned int texture)
{
	glPushAttrib(GL_ENABLE_BIT);
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, texture);
		draw::begin(draw::QUADS);
		draw::texCoord(0, 1);
		draw::vertex(x, y);
		draw::texCoord(0, 0);
		draw::vertex(x, y + h);
		draw::texCoord(1, 0);
		draw::vertex(x + w, y + h);
		draw::texCoord(1, 1);
		draw::vertex(x + w, y);
		draw::end();
		glPopAttrib();
}

void renderTexturedQuadSmooth(int x, int y, int w, int h, unsigned int texture)
{
	float curColor[4];
	glGetFloatv(GL_CURRENT_COLOR, curColor);

	glPushAttrib(GL_ENABLE_BIT);
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, texture);
		draw::begin(draw::QUAD_STRIP);
		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(0, 1);
		draw::vertex(x, y);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(0, 1);
		draw::vertex(x, y + 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(0, 1);
		draw::vertex(x + 10, y);

		draw::color(curColor[0], curColor[1], curColor[2], 1);
		draw::texCoord(0, 1);
		draw::vertex(x + 10, y + 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(1, 1);
		draw::vertex(x + w - 10, y);

		draw::color(curColor[0], curColor[1], curColor[2], 1);
		draw::texCoord(1, 1);
		draw::vertex(x + w - 10, y + 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(1, 1);
		draw::vertex(x + w, y);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(1, 1);
		draw::vertex(x + w, y + 10);
		draw::end();
		draw::begin(draw::QUAD_STRIP);
		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(0, 1);
		draw::vertex(x, y + 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(0, 0);
		draw::vertex(x, y + h - 10);

		draw::color(curColor[0], curColor[1], curColor[2], 1);
		draw::texCoord(0, 1);
		draw::vertex(x + 10, y + 10);

		draw::color(curColor[0], curColor[1], curColor[2], 1);
		draw::texCoord(0, 0);
		draw::vertex(x + 10, y + h - 10);

		draw::color(curColor[0], curColor[1], curColor[2], 1);
		draw::texCoord(1, 1);
		draw::vertex(x + w - 10, y + 10);

		draw::color(curColor[0], curColor[1], curColor[2], 1);
		draw::texCoord(1, 0);
		draw::vertex(x + w - 10, y + h - 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(1, 1);
		draw::vertex(x + w, y + 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(1, 0);
		draw::vertex(x + w, y + h - 10);
		draw::end();
		draw::begin(draw::QUAD_STRIP);
		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(0, 0);
		draw::vertex(x, y + h - 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(0, 0);
		draw::vertex(x, y + h);

		draw::color(curColor[0], curColor[1], curColor[2], 1);
		draw::texCoord(0, 0);
		draw::vertex(x + 10, y + h - 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(0, 0);
		draw::vertex(x + 10, y + h);

		draw::color(curColor[0], curColor[1], curColor[2], 1);
		draw::texCoord(1, 0);
		draw::vertex(x + w - 10, y + h - 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(1, 0);
		draw::vertex(x + w - 10, y + h);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(1, 0);
		draw::vertex(x + w, y + h - 10);

		draw::color(curColor[0], curColor[1], curColor[2], 0);
		draw::texCoord(1, 0);
		draw::vertex(x + w, y + h);
		draw::end();
		glPopAttrib();
}

void renderMenuQuad(int x, int y, int w, int h)
{
	glPushAttrib(GL_CURRENT_BIT);

		//--- Round corner of 5 units
		CVector4f color4;
		glGetFloatv(GL_CURRENT_COLOR, color4.s);

		if (gameVar.r_highDetailMenu)
		{
			draw::begin(draw::QUADS);
			draw::color(0, 0, 0, .25f);

			draw::vertex(x - 1, y);
			draw::vertex(x - 1, y + h);
			draw::vertex(x + w, y + h);
			draw::vertex(x + w, y);

			draw::vertex(x, y - 1);
			draw::vertex(x, y + h);
			draw::vertex(x + w, y + h);
			draw::vertex(x + w, y - 1);

			draw::vertex(x, y);
			draw::vertex(x, y + h + 1);
			draw::vertex(x + w, y + h + 1);
			draw::vertex(x + w, y);

			draw::vertex(x, y);
			draw::vertex(x, y + h);
			draw::vertex(x + w + 1, y + h);
			draw::vertex(x + w + 1, y);
			draw::end();

			draw::begin(draw::QUADS);
			draw::color((color4 * 1.2f).s);
			draw::vertex(x, y);
			draw::color((color4 * 1).s);
			draw::vertex(x, y + h / 2);
			draw::color((color4 * 1).s);
			draw::vertex(x + w, y + h / 2);
			draw::color((color4 * 1.2f).s);
			draw::vertex(x + w, y);

			draw::color((color4 * .9f).s);
			draw::vertex(x, y + h / 2);
			draw::color((color4 * 0.6f).s);
			draw::vertex(x, y + h);
			draw::color((color4 * 0.6f).s);
			draw::vertex(x + w, y + h);
			draw::color((color4 * .9f).s);
			draw::vertex(x + w, y + h / 2);
			draw::end();
		}
		else
		{
			draw::begin(draw::QUADS);
			draw::color((color4 * 1.2f).s);
			draw::vertex(x, y);
			draw::color((color4 * 0.6f).s);
			draw::vertex(x, y + h);
			draw::color((color4 * 0.6f).s);
			draw::vertex(x + w, y + h);
			draw::color((color4 * 1.2f).s);
			draw::vertex(x + w, y);
			draw::end();
		}
	glPopAttrib();
}

#endif


//
// Pour utiliser une fonction cubic spline pour pr�enir le lag appearance ;)
//
float cubicSpline(float x0, float x1, float x2, float x3, float t)
{
	return x0 * ((1 - t)*(1 - t)*(1 - t)) + x1 * 3 * t * ((1 - t)*(1 - t)) + x2 * 3 * (t*t) * (1 - t) + x3 * (t*t*t);
}

CVector3f cubicSpline(const CVector3f & x0, const CVector3f & x1, const CVector3f & x2, const CVector3f & x3, float t)
{
	return x0 * ((1 - t)*(1 - t)*(1 - t)) + x1 * 3 * t * ((1 - t)*(1 - t)) + x2 * 3 * (t*t) * (1 - t) + x3 * (t*t*t);
}



//
// On check sphere-to-box
//
bool sphereToBox(CVector3f& p1, CVector3f& p2, CVector3f& omin, CVector3f& omax, CVector3f & radius)
{
 	CVector3f min = omin - radius;
	CVector3f max = omax + radius;
    CVector3f d = (p2 - p1) * 0.5f;
    CVector3f e = (max - min) * 0.5f;
    CVector3f c = p1 + d - (min + max) * 0.5f;
    CVector3f ad = CVector3f(fabsf(d[0]),fabsf(d[1]),fabsf(d[2])); // Returns same vector with all components positive

    if (fabsf(c[0]) > e[0] + ad[0])
        return false;
    if (fabsf(c[1]) > e[1] + ad[1])
        return false;
    if (fabsf(c[2]) > e[2] + ad[2])
        return false;
  
    if (fabsf(d[1] * c[2] - d[2] * c[1]) > e[1] * ad[2] + e[2] * ad[1]/* + EPSILON*/)
        return false;
    if (fabsf(d[2] * c[0] - d[0] * c[2]) > e[2] * ad[0] + e[0] * ad[2]/* + EPSILON*/)
        return false;
    if (fabsf(d[0] * c[1] - d[1] * c[0]) > e[0] * ad[1] + e[1] * ad[0]/* + EPSILON*/)
        return false;
            
    return true;
}



//
// Distance entre un point et une droite (2 sqrtf() dans fonction)
//
bool segmentToSphere(CVector3f & p1, CVector3f & p2, CVector3f & c, float radius)
{
	// Vecteur directeur
	CVector3f u = p2 - p1;
	float l = u.length();
	u /= l;

	// Vecteur vers les points
	CVector3f p = c - p1;

	// Projection distance
	float d = dot(p, u);

	// On trouve le point le plus proche sur le segment
	CVector3f r;
	if (d < 0)
	{
		r = p1;
	}
	else if (d > l)
	{
		r = p2;
	}
	else
	{
		r = p1 + u * d;
	}

	// On check la distance du point �l'axe
	if (distanceSquared(r, c) <= radius*radius)
	{
		// On ajuste notre p2
		p2 = r;
		return true;
	}

/*	;
	CVector3f D = H - P0;

	// On projecte D sur A
	CVector3f d = projection(D, A);

	// On clamp pour pas qu'on le d�asse
	if (dot(d, A) < 0) d = P0;
	if (distanceSquared(CVector3f(), d) > distanceSquared(P0, P1)) d = P1;

	// On pogne le point sur l'axe (notre seul sqrt de la fonction
	CVector3f R = P0 + A * d.length();

	// On check la distance du point �l'axe
	if (distanceSquared(R, H) <= r1*r1)
	{
		// On ajuste notre p2 (ici appel�P1)
		P1 = R;
		return true;
	}*/

	return false;
}

