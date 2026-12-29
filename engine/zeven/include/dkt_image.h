// Image files decoded to the pixel rows that dkt hands to OpenGL (ROBO-233).
// Rows run bottom to top and channels are RGB or RGBA.
#pragma once

#include <vector>

namespace bv2
{
	struct DecodedImage
	{
		int width = 0;
		int height = 0;
		int bytesPerPixel = 0; // 3 (RGB) or 4 (RGBA)
		std::vector<unsigned char> pixels;
	};

	// PNG through stb_image: RGBA when the file has alpha, otherwise RGB, flipped to bottom-up rows
	bool decodePng(const char* path, DecodedImage& out);

	// decodePng for a path that ends in png (any case); false for anything else or an unreadable file
	bool decodeImageFile(const char* path, DecodedImage& out);
}
