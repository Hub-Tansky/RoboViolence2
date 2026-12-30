// ROBO-441: engine/render keeps OpenGL's normals under GL_RESCALE_NORMAL, and frees textures while the window is hidden.
// ROBO-442: MSAA smooths a slanted edge and leaves a menu's one pixel line sharp; a level the device can't do gets a lower one.
// A smoothed edge doesn't show the next picture of an atlas, and a texture seen at a slant keeps its stripes.
// ROBO-467: nor does it change a surface's mipmap at its edge, or the line between two floor plates.
#include "gl_state.h"
#include "gpu.h"
#include "render.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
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
		if (!window || !robo::render::start(window, 0))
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

	// Pixels of the last frame that are neither black nor white, and white ones
	struct Counted
	{
		int grey, white;
	};

	Counted draw(GLenum mode, const std::vector<float>& positions, const std::vector<float>& uvs = {})
	{
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		glVertexPointer(3, GL_FLOAT, 0, positions.data());
		if (!uvs.empty())
		{
			glEnableClientState(GL_TEXTURE_COORD_ARRAY);
			glTexCoordPointer(2, GL_FLOAT, 0, uvs.data());
		}
		glDrawArrays(mode, 0, static_cast<GLsizei>(positions.size() / 3));
		glDisableClientState(GL_TEXTURE_COORD_ARRAY);
		const std::vector<unsigned char> rgb = robo::render::readFrame(64, 64);
		Counted out = {};
		for (size_t i = 0; i < rgb.size(); i += 3)
			if (rgb[i] > 250)
				++out.white;
			else if (rgb[i] > 5)
				++out.grey;
		return out;
	}

	// 64 x 64, white where white(x) is true, black elsewhere
	template <class White>
	GLuint makeStriped(White white, GLenum min, GLenum mag)
	{
		std::vector<unsigned char> rgb;
		for (int i = 0; i < 64 * 64; ++i)
			rgb.insert(rgb.end(), 3, white(i % 64) ? 255 : 0);
		GLuint texture = 0;
		glGenTextures(1, &texture);
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 64, 64, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
		return texture;
	}

	// Perspective that maps x and y at z -1 as smoothEdgesSharpLines' flat projection does
	void startWorld()
	{
		const float perspective[16] = {1 / 32.f, 0, 0, 0, 0, -1 / 32.f, 0, 0, 1, -1, 0, -1, 0, 0, 0, 0};
		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glLoadIdentity();
		glMultMatrixf(perspective);
	}

	void endWorld()
	{
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
	}

	// The black half of an atlas in the world, on a rectangle that ends inside a pixel: no white from the other half
	Counted drawAtlasHalf()
	{
		const GLuint atlas = makeStriped([](int x)
										 { return x >= 32; }, GL_NEAREST, GL_NEAREST);
		startWorld();
		const Counted out = draw(GL_TRIANGLES, {8, 8, -1, 8, 56, -1, 20.3f, 8, -1, 20.3f, 8, -1, 8, 56, -1, 20.3f, 56, -1},
								 {0, 0, 0, 1, .5f, 0, .5f, 0, 0, 1, .5f, 1});
		endWorld();
		glDeleteTextures(1, &atlas);
		glDisable(GL_TEXTURE_2D);
		return out;
	}

	// Stripes two texels wide, squeezed 8 times along their length as on a wall seen from above
	Counted drawSqueezedStripes()
	{
		const GLuint stripes = makeStriped([](int x)
										   { return (x & 2) != 0; }, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
		const Counted out = draw(GL_TRIANGLES, {0, 0, 0, 0, 64, 0, 64, 0, 0, 64, 0, 0, 0, 64, 0, 64, 64, 0},
								 {0, 0, 0, 8, 1, 0, 1, 0, 0, 8, 1, 8});
		glDeleteTextures(1, &stripes);
		glDisable(GL_TEXTURE_2D);
		return out;
	}

	// Stripes drawn at their own size, as text is: no grey, not even where the rectangle's two triangles meet
	Counted drawTextLikeStripes()
	{
		const GLuint stripes = makeStriped([](int x)
										   { return (x & 1) != 0; }, GL_LINEAR, GL_LINEAR);
		const Counted out = draw(GL_QUADS, {0, 0, 0, 0, 64, 0, 64, 64, 0, 64, 0, 0}, {0, 0, 0, 1, 1, 1, 1, 0});
		glDeleteTextures(1, &stripes);
		glDisable(GL_TEXTURE_2D);
		return out;
	}

	// Three floor plates in the world that meet inside pixels, at less than half the texture's size; the last frame's pixels
	std::vector<unsigned char> drawPlates(GLuint plate, bool seamless)
	{
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SEAMLESS, seamless);
		std::vector<float> positions, uvs;
		for (const float x : {-4.7f, 20.3f, 45.3f})
			for (const int corner : {0, 1, 2, 0, 2, 3})
			{
				const float u = corner == 1 || corner == 2, v = corner > 1;
				positions.insert(positions.end(), {x + 25 * u, 70 * v - 3, -1});
				uvs.insert(uvs.end(), {u, 3 * v});
			}
		startWorld();
		draw(GL_TRIANGLES, positions, uvs);
		endWorld();
		glDeleteTextures(1, &plate);
		glDisable(GL_TEXTURE_2D);
		return robo::render::readFrame(64, 64);
	}

	int largestDifference(const std::vector<unsigned char>& a, const std::vector<unsigned char>& b)
	{
		int out = 0;
		for (size_t i = 0; i < a.size(); ++i)
			out = std::max(out, std::abs(a[i] - b[i]));
		return out;
	}

	bool smoothEdgesSharpLines()
	{
		std::vector<unsigned char> stripedPlates, linedPlates; // without MSAA
		for (const int msaa : {0, 4, 5, 8})
		{
			SDL_Window* window = SDL_Init(SDL_INIT_VIDEO) ? SDL_CreateWindow("test_render", 64, 64, 0) : nullptr;
			if (!window || !robo::render::start(window, msaa))
			{
				printf("no device with MSAA %d: %s\n", msaa, SDL_GetError());
				return false;
			}
			glDisable(GL_LIGHTING);
			glDisable(GL_RESCALE_NORMAL);
			glViewport(0, 0, 64, 64);
			glMatrixMode(GL_PROJECTION);
			glLoadIdentity();
			glOrtho(0, 64, 64, 0, -1, 1);
			glMatrixMode(GL_MODELVIEW);
			glLoadIdentity();
			glColor4f(1, 1, 1, 1);
			glEnableClientState(GL_VERTEX_ARRAY);
			const Counted slanted = draw(GL_TRIANGLES, {0, 0, 0, 0, 64, 0, 40, 64, 0});
			const Counted line = draw(GL_QUADS, {8.3f, 20.3f, 0, 8.3f, 21.3f, 0, 40.3f, 21.3f, 0, 40.3f, 20.3f, 0});
			const Counted atlas = drawAtlasHalf(), stripes = drawSqueezedStripes(), text = drawTextLikeStripes();
			// One texel stripes are an even grey in the right mipmap; dark edges make the line between two plates
			const std::vector<unsigned char> striped = drawPlates(makeStriped([](int x)
																			  { return (x & 1) != 0; }, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR),
																  false);
			const std::vector<unsigned char> lined = drawPlates(makeStriped([](int x)
																			{ return x > 1 && x < 62; }, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR),
																true);
			if (msaa == 0)
				stripedPlates = striped, linedPlates = lined;
			const int mipmap = largestDifference(striped, stripedPlates), plateLine = largestDifference(lined, linedPlates);
			robo::render::stop();
			SDL_DestroyWindow(window);
			SDL_Quit();
			printf("MSAA %d: %d grey pixels on the slanted edge; line of %d white and %d grey\n", msaa, slanted.grey, line.white, line.grey);
			printf("  atlas: %d from the next picture; stripes: %d white; text: %d white and %d grey\n", atlas.white + atlas.grey,
				   stripes.white, text.white, text.grey);
			printf("  floor plates, difference from no MSAA: %d in the mipmap, %d in the line\n", mipmap, plateLine);
			if ((slanted.grey > 0) != (msaa > 0) || line.white != 32 || line.grey != 0 ||
				atlas.white + atlas.grey != 0 || stripes.white != 2048 || text.white != 2048 || text.grey != 0 ||
				mipmap > 4 || plateLine > 4)
				return false;
		}
		return true;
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
	if (!smoothEdgesSharpLines())
	{
		printf("FAIL: MSAA\n");
		return 1;
	}
#endif
	return 0;
}
