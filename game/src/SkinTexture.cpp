// ROBO-258: full-colour skins with a team mask. Images are decoded on the CPU (dkt_image), not read back from OpenGL,
// so the same code serves any GL flavour.
#include "SkinTexture.h"

#include "AssetRegistry.h"
#include "Skins.h"
#include "dkt.h"
#include "dkt_image.h"

#include <map>
#include <utility>
#include <string>

namespace
{
	struct FullSkin
	{
		bool ok = false;
		bv2::DecodedImage colour;
		bv2::DecodedImage mask;
	};

	// Decoded once per name: a ball repaints on every spawn and team change. Only skins that loaded are kept, so a
	// pack stacked later (the art pack, ADR ROBO-260) still shows.
	const FullSkin& fullSkin(const std::string& name)
	{
		static std::map<std::string, FullSkin> cache;
		static const FullSkin none;
		auto it = cache.find(name);
		if (it != cache.end())
			return it->second;
		const std::string colourId = bv2::skins::colourId(name), maskId = bv2::skins::maskId(name);
		// only ids a pack lists: an unknown id would print a warning per name a peer sends
		if (!bv2::assetKnown(colourId.c_str()) || !bv2::assetKnown(maskId.c_str()))
			return none;
		FullSkin skin;
		if (!bv2::decodeImageFile(bv2::assetPath(colourId.c_str()), skin.colour) ||
			!bv2::decodeImageFile(bv2::assetPath(maskId.c_str()), skin.mask) || skin.colour.width != skin.mask.width ||
			skin.colour.height != skin.mask.height || skin.colour.bytesPerPixel < 3)
			return none;
		skin.ok = true;
		return cache.emplace(name, std::move(skin)).first->second;
	}

	void toFloats(const CColor3f& c, float out[3])
	{
		out[0] = c[0];
		out[1] = c[1];
		out[2] = c[2];
	}
}

namespace bv2
{
	void paintSkinTexture(unsigned int* texture, const CString& name, const CColor3f& maskColour)
	{
		float colour[3];
		toFloats(maskColour, colour);
		const FullSkin& full = fullSkin(skins::drawnName(name.s ? name.s : ""));
		if (full.ok)
		{
			std::vector<unsigned char> pixels = full.colour.pixels;
			skins::paintMask(pixels, full.colour.bytesPerPixel, full.mask.pixels, full.mask.bytesPerPixel, full.colour.width,
							 full.colour.height, colour);
			dktCreateTextureFromBuffer(texture, pixels.data(), full.colour.width, full.colour.height, full.colour.bytesPerPixel,
									   DKT_FILTER_TRILINEAR);
			return;
		}
		const int width = 64, height = 32;
		std::vector<unsigned char> plain((size_t)width * height * 3);
		for (size_t k = 0; k < plain.size(); ++k)
			plain[k] = skins::toByte(colour[k % 3] * 255.0f);
		dktCreateTextureFromBuffer(texture, plain.data(), width, height, 3, DKT_FILTER_TRILINEAR);
	}
}
