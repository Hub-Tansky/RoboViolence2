// ROBO-441: engine/render keeps OpenGL's normals under GL_RESCALE_NORMAL, and frees textures while the window is hidden.
#include "gl_state.h"
#include "gpu.h"
#include "render.h"

#include <SDL3/SDL.h>
#include <cmath>
#include <fstream>
#include <stdio.h>
#include <vector>

namespace
{
	// Rotation times diag(1, 2, 4). GL_RESCALE_NORMAL divides by the length of the inverse's third row, 1/4 here.
	bool normalsRescale()
	{
		const float c = 0.6f, s = 0.8f;
		const float modelView[16] = {c, 0, -s, 0, 0, 2, 0, 0, 4 * s, 0, 4 * c, 0, 0, 0, 0, 1};
		const float positions[9] = {}, normal[3] = {1, 0, 0};
		glMatrixMode(GL_MODELVIEW);
		glMultMatrixf(modelView);
		glEnable(GL_LIGHTING);
		glEnable(GL_RESCALE_NORMAL);
		glNormal3fv(normal);
		glEnableClientState(GL_VERTEX_ARRAY);
		glVertexPointer(3, GL_FLOAT, 0, positions);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		const std::vector<robo::render::Vertex>& vertices = robo::render::frame().vertices;
		if (vertices.empty())
			return false;
		const float* got = vertices[0].normal;
		printf("normal %g %g %g\n", got[0], got[1], got[2]);
		return std::fabs(got[0] - 4 * c) < 0.001f && std::fabs(got[1]) < 0.001f && std::fabs(got[2] + 4 * s) < 0.001f;
	}

#ifdef __linux__
	long residentMb()
	{
		long size = 0, resident = 0;
		std::ifstream("/proc/self/statm") >> size >> resident;
		return resident / 256;
	}

	// A server can repaint skins while the player's window is minimised
	bool hiddenWindowFreesTextures()
	{
		SDL_Window* window = SDL_Init(SDL_INIT_VIDEO) ? SDL_CreateWindow("test_render", 64, 64, 0) : nullptr;
		if (!window || !robo::render::start(window))
		{
			printf("no device: %s\n", SDL_GetError());
			return false;
		}
		const std::vector<unsigned char> rgba(512 * 256 * 4);
		const long before = residentMb();
		for (int i = 0; i < 1500; ++i)
		{
			SDL_GPUTexture* texture = robo::render::makeTexture(512, 256, rgba.data());
			if (!texture)
				return false;
			robo::render::releaseTexture(texture);
			robo::render::present(false);
		}
		const long grown = residentMb() - before;
		robo::render::present(true); // the window comes back
		printf("grew by %ld MB\n", grown);
		robo::render::stop();
		SDL_DestroyWindow(window);
		SDL_Quit();
		return grown < 500; // about 1800 when nothing is freed
	}
#endif
}

int main()
{
	if (!normalsRescale())
	{
		printf("FAIL: rescaled normal\n");
		return 1;
	}
#ifdef __linux__
	if (!hiddenWindowFreesTextures())
	{
		printf("FAIL: hidden window\n");
		return 1;
	}
#endif
	return 0;
}
