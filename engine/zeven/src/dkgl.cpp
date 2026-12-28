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


#include "dkgli.h"
#include "dkw.h"

#include <SDL3/SDL.h>
#include <cmath>
#include <utility>

int CDkgl::colorDepth=16;
void * CDkgl::context = 0;


void dkglEnableVsync(bool vsync)
{
	SDL_GL_SetSwapInterval(vsync ? 1 : 0);
}

//
// Pour créer le context openGL (rendering context)
//
int				 dkglCreateContext(int colorDepth)
{
	CDkgl::colorDepth = colorDepth;

	SDL_Window * window = (SDL_Window *)dkwGetWindow();
	if (!window)
		return 0;

	SDL_GLContext ctx = SDL_GL_CreateContext(window);
	if (!ctx)
		return 0;
	CDkgl::context = ctx;
	SDL_GL_MakeCurrent(window, ctx);

	// Entry points for OpenGL 2.1 plus the extensions listed in the glad build
	if (!gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress))
	{
		SDL_GL_DestroyContext(ctx);
		CDkgl::context = 0;
		return 0;
	}
	return 1;
}



//
// Pour afficher le back buffer
//
void			 dkglSwapBuffers()
{
	SDL_Window * window = (SDL_Window *)dkwGetWindow();
	if (window && CDkgl::context)
		SDL_GL_SwapWindow(window);
}

//
// Pour revenir en vue 3D
//
void			 dkglPopOrtho()
{
	// On pop nos matrice
			glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	// On pop nos attribs
	glPopAttrib();
}



//
// Pour setter la vue en 2D
//
void			 dkglPushOrtho(float mWidth, float mHeight)
{
	// On push les attribs pour certaines modifications
	glPushAttrib(GL_ENABLE_BIT | GL_POLYGON_BIT);
//	glCullFace(GL_BACK);

	// En mode 2D on ne veux pas de z-buffer
	glDisable(GL_DEPTH_TEST);

	// On push nos matrice et on set la matrice ortho
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
		glLoadIdentity();
		glOrtho(0,mWidth,mHeight,0,-9999,9999);
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
			glLoadIdentity();
}

//
// Pour rapidement créer une lumière dans votre scene (très basic)
//
void			 dkglSetPointLight(int ID, float x, float y, float z, float r, float g, float b)
{
	glEnable(GL_LIGHTING);
	glEnable(GL_LIGHT0 + ID);
	float pos[] = {x,y,z,1};
	float amb[] = {r/6,g/6,b/6,1};
	float diff[] = {r,g,b,1};
	float spec[] = {r,g,b,1};

	glLightfv(GL_LIGHT0 + ID, GL_POSITION, pos);
	glLightfv(GL_LIGHT0 + ID, GL_AMBIENT, amb);
	glLightfv(GL_LIGHT0 + ID, GL_DIFFUSE, diff);
	glLightfv(GL_LIGHT0 + ID, GL_SPECULAR, spec);
}



//
// On set la vue de la perspective là
//
void			 dkglSetProjection(float mFieldOfView, float mNear, float mFar, float mWidth, float mHeight)
{
	// On met la matrice de projection pour ce créer une vue perspective
	glMatrixMode(GL_PROJECTION);

	// On remet cette matrice à identity
	glLoadIdentity();

	// On ajuste la matrice de projection
	const double cotangent = 1 / std::tan(mFieldOfView / 2 * 3.14159265358979323846 / 180);
	const double depth = (double)mFar - mNear;
	const double perspective[16] = {cotangent / (mWidth / mHeight), 0, 0, 0,
									0, cotangent, 0, 0,
									0, 0, -((double)mFar + mNear) / depth, -1,
									0, 0, -2.0 * mNear * mFar / depth, 0};
	glMultMatrixd(perspective);

	// On remet cette de model view (qui est celle de la position et l'orientation)
	glMatrixMode(GL_MODELVIEW);

	// La model view à identity
	glLoadIdentity();
}



//
// Pour bien fermer tout ça
//
void			 dkglShutDown()
{
	if (CDkgl::context)
	{
		SDL_GL_DestroyContext((SDL_GLContext)CDkgl::context);
		CDkgl::context = 0;
	}
}

void dkglLookAt(float eyeX, float eyeY, float eyeZ, float targetX, float targetY, float targetZ, float upX, float upY, float upZ)
{
	CVector3f forward(targetX - eyeX, targetY - eyeY, targetZ - eyeZ);
	CVector3f up(upX, upY, upZ);
	normalize(forward);
	CVector3f side = cross(forward, up);
	normalize(side);
	up = cross(side, forward);
	const float view[16] = {side[0], up[0], -forward[0], 0,
							side[1], up[1], -forward[1], 0,
							side[2], up[2], -forward[2], 0,
							0, 0, 0, 1};
	glMultMatrixf(view);
	glTranslatef(-eyeX, -eyeY, -eyeZ);
}

namespace
{
	// Column-major, like GL
	struct Matrix
	{
		double m[16];
	};

	// Model view to clip space
	Matrix currentTransform()
	{
		Matrix model, projection, result;
		glGetDoublev(GL_MODELVIEW_MATRIX, model.m);
		glGetDoublev(GL_PROJECTION_MATRIX, projection.m);
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
			{
				double sum = 0;
				for (int k = 0; k < 4; ++k)
					sum += projection.m[k * 4 + row] * model.m[column * 4 + k];
				result.m[column * 4 + row] = sum;
			}
		return result;
	}

	// The point through the matrix, divided by w
	void transform(const Matrix& matrix, const double (&in)[3], double (&out)[3])
	{
		double v[4];
		for (int row = 0; row < 4; ++row)
			v[row] = matrix.m[row] * in[0] + matrix.m[4 + row] * in[1] + matrix.m[8 + row] * in[2] + matrix.m[12 + row];
		for (int i = 0; i < 3; ++i)
			out[i] = v[3] != 0 ? v[i] / v[3] : 0;
	}

	// Gauss-Jordan with row pivots; a perspective camera always has an inverse
	Matrix inverse(Matrix a)
	{
		Matrix result = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
		for (int i = 0; i < 4; ++i)
		{
			int pivot = i;
			for (int row = i + 1; row < 4; ++row)
				if (std::fabs(a.m[i * 4 + row]) > std::fabs(a.m[i * 4 + pivot]))
					pivot = row;
			const double scale = a.m[i * 4 + pivot];
			if (scale == 0)
				return result;
			for (int column = 0; column < 4; ++column)
			{
				std::swap(a.m[column * 4 + i], a.m[column * 4 + pivot]);
				std::swap(result.m[column * 4 + i], result.m[column * 4 + pivot]);
				a.m[column * 4 + i] /= scale;
				result.m[column * 4 + i] /= scale;
			}
			for (int row = 0; row < 4; ++row)
			{
				const double factor = a.m[i * 4 + row];
				if (row == i)
					continue;
				for (int column = 0; column < 4; ++column)
				{
					a.m[column * 4 + row] -= factor * a.m[column * 4 + i];
					result.m[column * 4 + row] -= factor * result.m[column * 4 + i];
				}
			}
		}
		return result;
	}
} // namespace

//
// Pour projeter la mouse ou un point 2D quelconque
//
CVector3f		 dkglUnProject(CVector2i & pos2D, float zRange)
{
	GLint viewport[4];
	glGetIntegerv(GL_VIEWPORT, viewport);
	const double in[3] = {2.0 * (pos2D[0] - viewport[0]) / viewport[2] - 1, 2.0 * (pos2D[1] - viewport[1]) / viewport[3] - 1,
						  2.0 * zRange - 1};
	double out[3];
	transform(inverse(currentTransform()), in, out);
	return CVector3f((float)out[0], (float)out[1], (float)out[2]);
}


CVector3f		 dkglProject(const CVector3f & pos3D)
{
	GLint viewport[4];
	glGetIntegerv(GL_VIEWPORT, viewport);
	const double in[3] = {pos3D[0], pos3D[1], pos3D[2]};
	double out[3];
	transform(currentTransform(), in, out);
	return CVector3f((float)(viewport[0] + viewport[2] * (out[0] + 1) / 2), (float)(viewport[1] + viewport[3] * (out[1] + 1) / 2),
					 (float)((out[2] + 1) / 2));
}
