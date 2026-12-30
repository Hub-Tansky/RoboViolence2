// ROBO-233: image decoding for dkt, apart from OpenGL so it can be tested headless.
#include "dkt_image.h"

#include "platform.h"

#include <cstdio>
#include <cstring>

// stb_image only for PNG and JPEG; static so it can't clash with another copy in a linked library
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "stb_image.h"

namespace bv2
{
	bool decodePng(const char* path, DecodedImage& out, long offset)
	{
		FILE* file = fopen(path, "rb");
		if (!file)
			return false;
		fseek(file, offset, SEEK_SET);
		int w = 0, h = 0, channels = 0;
		if (!stbi_info_from_file(file, &w, &h, &channels))
		{
			fclose(file);
			return false;
		}
		// Grey + alpha and RGBA keep their alpha
		const int wanted = (channels == 2 || channels == 4) ? 4 : 3;
		unsigned char* data = stbi_load_from_file(file, &w, &h, &channels, wanted);
		fclose(file);
		if (!data)
			return false;
		out.width = w;
		out.height = h;
		out.bytesPerPixel = wanted;
		const size_t row = size_t(w) * size_t(wanted);
		out.pixels.resize(row * size_t(h));
		// PNG rows run top to bottom; OpenGL starts at the bottom
		for (int y = 0; y < h; ++y)
			std::memcpy(out.pixels.data() + size_t(y) * row, data + size_t(h - 1 - y) * row, row);
		stbi_image_free(data);
		return true;
	}

	bool decodeImageFile(const char* path, DecodedImage& out, long offset)
	{
		// The last three letters, as dktCreateTextureFromFile always checked them
		const size_t n = path ? strlen(path) : 0;
		if (n >= 3 && strnicmp(path + n - 3, "png", 3) == 0)
			return decodePng(path, out);
		if (n >= 5 && strnicmp(path + n - 5, "mjpeg", 5) == 0)
			return decodePng(path, out, offset);
		return false;
	}
}
