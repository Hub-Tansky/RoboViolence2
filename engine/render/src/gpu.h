#ifndef ROBO_RENDER_GPU_H
#define ROBO_RENDER_GPU_H

// The recorded frame: gl_state.cpp fills it, gpu.cpp sends it to SDL_GPU

#include <SDL3/SDL_gpu.h>
#include <tuple>
#include <vector>

namespace robo::render
{
	struct Vertex
	{
		float position[3];
		float uv[2];
		float normal[3];
		float color[4];
	};

	// The three blocks match shaders/fixed.hlsl
	struct TransformBlock
	{
		float modelView[16], projection[16], texture[16]; // column by column
		float maskS[4], maskT[4];
	};

	constexpr int LIGHTS = 8;

	struct LightingBlock
	{
		float normal[16];
		float ambient[4], diffuse[4], specular[4], emission[4];
		struct
		{
			float position[4], ambient[4], diffuse[4], specular[4];
		} lights[LIGHTS];
		float shininess;
		int lightCount, lit, colorMaterial;
	};

	struct FragmentBlock
	{
		float fogColor[4];
		float fogStart, fogEnd, alphaAbove, lodBias;
	};

	struct PipelineKey
	{
		SDL_GPUPrimitiveType primitive;
		SDL_GPUFillMode fill;
		SDL_GPUCullMode cull;
		bool blend;
		SDL_GPUBlendFactor source, destination;
		bool colorWrite;
		bool depthTest, depthWrite;
		SDL_GPUCompareOp depthFunc;
		float offsetFactor, offsetUnits;

		auto tie() const
		{
			return std::tie(primitive, fill, cull, blend, source, destination, colorWrite, depthTest, depthWrite, depthFunc, offsetFactor, offsetUnits);
		}
		bool operator<(const PipelineKey& other) const { return tie() < other.tie(); }
	};

	struct SamplerKey
	{
		SDL_GPUFilter min = SDL_GPU_FILTER_LINEAR, mag = SDL_GPU_FILTER_LINEAR;
		SDL_GPUSamplerMipmapMode mip = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
		SDL_GPUSamplerAddressMode wrapS = SDL_GPU_SAMPLERADDRESSMODE_REPEAT, wrapT = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
		float maxLevel = 1000;

		auto tie() const { return std::tie(min, mag, mip, wrapS, wrapT, maxLevel); }
		bool operator<(const SamplerKey& other) const { return tie() < other.tie(); }
	};

	// One draw, or a clear when count is 0
	struct Command
	{
		Uint32 first, count;
		PipelineKey pipeline;
		SDL_GPUTextureSamplerBinding textures[2];
		size_t transform, lighting, fragment; // indices in Frame
		SDL_GPUViewport viewport;
		SDL_Rect scissor;
		bool clearColor, clearDepth;
		SDL_FColor color;
	};

	struct Frame
	{
		std::vector<Vertex> vertices;
		std::vector<TransformBlock> transforms;
		std::vector<LightingBlock> lightings;
		std::vector<FragmentBlock> fragments;
		std::vector<Command> commands;
	};

	Frame& frame();
	SDL_Point targetSize(); // in pixels

	// Without a device: null
	SDL_GPUTexture* makeTexture(int width, int height, const unsigned char* rgba);
	void releaseTexture(SDL_GPUTexture* texture); // after the draws recorded so far
	SDL_GPUTextureSamplerBinding textureBinding(SDL_GPUTexture* texture, const SamplerKey& sampler); // null: plain white
} // namespace robo::render

#endif
