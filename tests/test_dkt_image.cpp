// ROBO-233: a PNG decodes to what dkt uploads: size, bytes per pixel, bottom-up rows. No GL context needed.
#include "dkt_image.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

static int g_fail = 0;

static void check(bool ok, const char* what)
{
	if (!ok)
	{
		std::printf("FAIL: %s\n", what);
		g_fail = 1;
	}
}

// Rows given top to bottom
static void decodesBottomUp(const std::string& dir, const char* name, int w, int h, int bpp, const std::vector<unsigned char>& topDown)
{
	const std::string png = dir + "/" + name + ".PNG"; // upper case: any case works
	stbi_write_png(png.c_str(), w, h, bpp, topDown.data(), w * bpp);
	bv2::DecodedImage image;
	check(bv2::decodeImageFile(png.c_str(), image), "the PNG didn't decode");
	check(image.width == w && image.height == h && image.bytesPerPixel == bpp, "PNG size or bytes per pixel");
	std::vector<unsigned char> bottomUp;
	for (int y = h - 1; y >= 0; --y)
		bottomUp.insert(bottomUp.end(), topDown.begin() + y * w * bpp, topDown.begin() + (y + 1) * w * bpp);
	check(image.pixels == bottomUp, "PNG pixels differ (row order or channel order)");
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		std::printf("usage: test_dkt_image <scratch dir>\n");
		return 2;
	}
	const std::string dir = argv[1];

	// 3x2 RGB, every pixel different
	decodesBottomUp(dir, "rgb", 3, 2, 3, {255, 0, 0, 0, 255, 0, 0, 0, 255, 10, 20, 30, 40, 50, 60, 70, 80, 90});
	// 2x2 RGBA with partial alpha
	decodesBottomUp(dir, "rgba", 2, 2, 4, {255, 0, 0, 0, 0, 255, 0, 64, 0, 0, 255, 128, 1, 2, 3, 255});

	// Grey PNG: RGB with the grey in each channel; grey + alpha: RGBA
	const unsigned char grey[4] = {0, 85, 170, 255};
	const std::string greyPath = dir + "/grey.png";
	stbi_write_png(greyPath.c_str(), 2, 2, 1, grey, 2);
	bv2::DecodedImage g;
	check(bv2::decodePng(greyPath.c_str(), g) && g.bytesPerPixel == 3, "grey PNG is not RGB");
	check(g.pixels.size() == 12 && g.pixels[0] == 170 && g.pixels[1] == 170 && g.pixels[2] == 170, "grey PNG bottom-left pixel");
	const unsigned char greyAlpha[2] = {200, 100};
	const std::string gaPath = dir + "/grey-alpha.png";
	stbi_write_png(gaPath.c_str(), 1, 1, 2, greyAlpha, 2);
	bv2::DecodedImage ga;
	check(bv2::decodePng(gaPath.c_str(), ga) && ga.bytesPerPixel == 4 && ga.pixels.size() == 4 && ga.pixels[3] == 100,
		  "grey + alpha PNG is not RGBA");

	// ROBO-466: the second of two JPEG frames in one file
	const std::string clip = dir + "/clip.mjpeg", second = dir + "/second.jpg";
	const std::vector<unsigned char> black(8 * 8 * 3, 0), white(8 * 8 * 3, 255);
	stbi_write_jpg(clip.c_str(), 8, 8, 3, black.data(), 90);
	stbi_write_jpg(second.c_str(), 8, 8, 3, white.data(), 90);
	std::ifstream in(second, std::ios::binary);
	std::ofstream out(clip, std::ios::binary | std::ios::app);
	out.seekp(0, std::ios::end);
	const long offset = (long)out.tellp();
	out << in.rdbuf();
	out.close();
	bv2::DecodedImage frame;
	check(bv2::decodeImageFile(clip.c_str(), frame, offset) && frame.width == 8 && frame.pixels.size() == 192 && frame.pixels[0] > 240,
		  "the second JPEG frame didn't decode");

	// Failures: missing file, not a PNG, unknown extension
	bv2::DecodedImage none;
	check(!bv2::decodeImageFile((dir + "/missing.png").c_str(), none), "a missing PNG decoded");
	const std::string junk = dir + "/junk.png";
	FILE* f = std::fopen(junk.c_str(), "wb");
	std::fputs("not a png at all", f);
	std::fclose(f);
	check(!bv2::decodeImageFile(junk.c_str(), none), "a file that isn't a PNG decoded");
	check(!bv2::decodeImageFile((dir + "/rgb.bmp").c_str(), none), "a .bmp decoded");
	check(!bv2::decodeImageFile(nullptr, none), "a null path decoded");

	if (!g_fail)
		std::printf("ok: PNG decodes bottom-up (RGB, RGBA, grey), failures rejected\n");
	return g_fail;
}
