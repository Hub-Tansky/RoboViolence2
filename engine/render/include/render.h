#ifndef ROBO_RENDER_H
#define ROBO_RENDER_H

#include <vector>

struct SDL_Window;

// The graphics device and its frame (SDL_GPU: Metal, Direct3D 12 or Vulkan)
namespace robo::render
{
	// False when the machine has no usable device or the window can't show its frames; SDL_GetError() says why.
	// msaa: samples a pixel for smooth edges (2, 4 or 8; less is off). A device without that many gets fewer, and the log says so.
	bool start(SDL_Window* window, int msaa);
	void stop();

	void setVsync(bool vsync);

	// Shows what was drawn since the last call. While the window is hidden, call it with false: it doesn't wait for the
	// screen, and it frees deleted textures.
	void present(bool visible);

	// The frame drawn so far (call before present) as top-down RGB rows
	std::vector<unsigned char> readFrame(int width, int height);
} // namespace robo::render

#endif
