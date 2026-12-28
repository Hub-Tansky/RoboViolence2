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

/// \brief Module de gestion d'OpenGL
///
/// \file dkgl.h
/// Ce module prend en charge la gestion d'un contexte OpenGL et offre plusieurs fonctions utilitaires lui étant rattaché. Ceci comprend :
/// 	- une fonction de création d'un contexte OpenGL
/// 	- une fonction de terminaison d'utilisation du module
/// 	- une fonction de permettant de vérifier le support d'extensions d'OpenGL
/// 	- des fonctions permettant de changer la façon dont l'environnement 3D est transféré sur une surface 2D (vue de perspective ou orthogonale)
/// 	- diverses autres fonctions utilitaires
///
/// Le contexte OpenGL est une structure de donnée utilisé par OpenGL qui contient une instance de cette librairie graphique.
///
/// \author David St-Louis (alias Daivuk)
/// \author Louis Poirier (à des fins de documentation seulement)
///


#ifndef DKGL_H
#define DKGL_H

#include "glheaders.h"

#include "CVector.h"

// Les fonction du DKG

/// \brief crée un contexte OpenGL
///
/// Cette fonction crée un contexte OpenGL essentiel au rendu. Elle doit être appelé avant tout autres appels à des fonctions de ce module ou d'OpenGL.
///
/// \param mDC Device Context de la fenêtre Windows
/// \param colorDepth nombre de bit utiliser pour chaque composant de couleur d'un pixel (16 ou 32.....donc 32)
/// \return true si la création du contexte a réussi, false sinon
/// Creates the OpenGL 2.1 compatibility context for the dkw window, makes it current and loads the entry points.
/// Returns 1 on success.
int				 dkglCreateContext(int colorDepth);

/// Presents the back buffer.
void			 dkglSwapBuffers();

/// \brief permet de revenir en mode de rendu en perspective
///
/// Cette fonction de passer du mode de rendu orthographique (surtout utilisé pour dessiner en 2D sur l'écran ou pour conserver le rapport des mesures comme dans les applications CAD) au mode de rendu en perspective 3D.
///
void			dkglPopOrtho();



/// \brief permet de passer en mode de rendu orthographique
///
/// Cette fonction passer du mode de rendu en perspective 3D au mode de rendu orthographique possédant une certaine dimension de rendu.
///
/// \param mWidth dimension en pixel du mode de rendu orthographique
/// \param mHeight dimension en pixel du mode de rendu orthographique
void			dkglPushOrtho(float mWidth, float mHeight);

/// enable vsync ( true or false )
void			dkglEnableVsync(bool enabled = true);


/// \brief active une lumière OpenGL
///
/// Cette fonction active une des 8 lumières qu'OpenGL offre avec les spécificités suivantes :
/// 	- position = {x,y,z,1}
/// 	- couleur ambiente = {r/4,g/4,b/4,1}
/// 	- couleur diffuse = {r,g,b,1}
/// 	- couleur spéculaire = {r,g,b,1}
///
/// \param ID Identifiant unique de la lumière (de 0 à 7)
/// \param x position de la lumière
/// \param y position de la lumière
/// \param z position de la lumière
/// \param r couleur de la lumière
/// \param g couleur de la lumière
/// \param b couleur de la lumière
void			dkglSetPointLight(int ID, float x, float y, float z, float r, float g, float b);



/// \brief spécifie et active un mode de rendu en perspective
///
/// Cette fonction spécifie et active un mode de rendu en perspective.
///
/// \param mFieldOfView angle de vue vertical en degrés
/// \param mNear distance la plus proche de la caméra pouvant posséder un rendu
/// \param mFar distance la plus éloignée de la caméra pouvant posséder un rendu
/// \param mWidth largeur de la fenètre (unité arbitraire, seul le ratio mWidth/mHeight importe vraiment)
/// \param mHeight hauteur de la fenètre (unité arbitraire)
void			dkglSetProjection(float mFieldOfView, float mNear, float mFar, float mWidth, float mHeight);



/// \brief détruit le contexte OpenGL précédemment créé
///
/// Cette fonction détruit le contexte OpenGL précédemment créé. Après l'appel, un nouvel appel à dkglCreateContext() devra être fait avant tout autres appels de fonctions de ce module ainsi que de fonctions provenant d'OpenGL.
///
void			dkglShutDown();



/// \brief transforme la position de la souris 2D en un vecteur 3D
///
/// Cette fonction permet de faire correspondre la position de la souris et une certaine valeur entre [0,1] à un vecteur 3D. Le vecteur est simplement construit en prenant la position de la souris et en y ajoutant zRange (z,y,zRange) et en y soustrayant la position de la caméra.
/// On obtient alors un vecteur que l'on multiplie par la valeur de profondeur la plus éloigné de la caméra pouvant posséder un rendu. C'est ce nouveau vecteur qui est retourné.
///
/// \param pos2D position de la souris à l'écran en pixel
/// \param zRange profondeur désirée (entre 0 et 1)
/// \return le nouveau vecteur représentant correspondant à la position de la souris en 3D à une certaine profondeur.
CVector3f		dkglUnProject(CVector2i & pos2D, float zRange);

CVector3f		dkglProject(const CVector3f & pos3D);

/// Points the camera from eye at target
void dkglLookAt(float eyeX, float eyeY, float eyeZ, float targetX, float targetY, float targetZ, float upX, float upY, float upZ);

#endif
