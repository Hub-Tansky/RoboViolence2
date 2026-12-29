#include "gpu.h"

#include "render.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <map>
#include <string>

#include "../shaders/shaders.inc"

namespace robo::render
{
	namespace
	{
		constexpr SDL_GPUTextureFormat COLOR_FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

		SDL_Window* s_window;
		bool s_claimed, s_vsync = true;
		SDL_GPUDevice* s_device;
		SDL_GPUShader *s_vertexShader, *s_fragmentShader;
		SDL_GPUTextureFormat s_depthFormat;
		std::map<PipelineKey, SDL_GPUGraphicsPipeline*> s_pipelines;
		std::map<SamplerKey, SDL_GPUSampler*> s_samplers;
		SDL_GPUTexture* s_white;
		std::vector<SDL_GPUTexture*> s_released;

		// Everything is drawn here, then copied to the window. With MSAA it is drawn into s_multisampled first
		SDL_GPUTexture *s_color, *s_depth, *s_multisampled;
		SDL_GPUSampleCount s_samples;
		SDL_Point s_size;

		SDL_GPUBuffer* s_vertexBuffer;
		SDL_GPUTransferBuffer* s_vertexUpload;
		Uint32 s_vertexBytes;

		Frame s_frame;

		SDL_GPUShader* makeShader(SDL_GPUShaderStage stage)
		{
			const bool vertex = stage == SDL_GPU_SHADERSTAGE_VERTEX;
			SDL_GPUShaderCreateInfo info = {};
			info.stage = stage;
			info.entrypoint = vertex ? "vertexMain" : "fragmentMain";
			info.num_samplers = vertex ? 0 : 2;
			info.num_uniform_buffers = vertex ? 2 : 1;
			const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(s_device);
			const auto use = [&info](SDL_GPUShaderFormat format, const unsigned char* code, size_t size)
			{
				info.format = format;
				info.code = code;
				info.code_size = size;
			};
			if (formats & SDL_GPU_SHADERFORMAT_SPIRV)
				vertex ? use(SDL_GPU_SHADERFORMAT_SPIRV, vertexSpirv, sizeof vertexSpirv) : use(SDL_GPU_SHADERFORMAT_SPIRV, fragmentSpirv, sizeof fragmentSpirv);
			else if (formats & SDL_GPU_SHADERFORMAT_DXIL)
				vertex ? use(SDL_GPU_SHADERFORMAT_DXIL, vertexDxil, sizeof vertexDxil) : use(SDL_GPU_SHADERFORMAT_DXIL, fragmentDxil, sizeof fragmentDxil);
			else
				vertex ? use(SDL_GPU_SHADERFORMAT_MSL, vertexMsl, sizeof vertexMsl) : use(SDL_GPU_SHADERFORMAT_MSL, fragmentMsl, sizeof fragmentMsl);
			return SDL_CreateGPUShader(s_device, &info);
		}

		SDL_GPUGraphicsPipeline* pipeline(const PipelineKey& key)
		{
			const auto found = s_pipelines.find(key);
			if (found != s_pipelines.end())
				return found->second;

			const SDL_GPUVertexBufferDescription buffer = {0, sizeof(Vertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
			const SDL_GPUVertexAttribute attributes[] = {
				{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, position)},
				{1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, uv)},
				{2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, normal)},
				{3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Vertex, color)},
			};
			SDL_GPUColorTargetDescription target = {};
			target.format = COLOR_FORMAT;
			target.blend_state.enable_blend = key.blend;
			target.blend_state.src_color_blendfactor = target.blend_state.src_alpha_blendfactor = key.source;
			target.blend_state.dst_color_blendfactor = target.blend_state.dst_alpha_blendfactor = key.destination;
			target.blend_state.color_blend_op = target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
			target.blend_state.enable_color_write_mask = !key.colorWrite;

			SDL_GPUGraphicsPipelineCreateInfo info = {};
			info.vertex_shader = s_vertexShader;
			info.fragment_shader = s_fragmentShader;
			info.vertex_input_state = {&buffer, 1, attributes, SDL_arraysize(attributes)};
			info.primitive_type = key.primitive;
			info.rasterizer_state.fill_mode = key.fill;
			info.rasterizer_state.cull_mode = key.cull;
			info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
			info.rasterizer_state.enable_depth_clip = true;
			info.rasterizer_state.enable_depth_bias = key.offsetFactor != 0 || key.offsetUnits != 0;
			info.rasterizer_state.depth_bias_slope_factor = key.offsetFactor;
			info.rasterizer_state.depth_bias_constant_factor = key.offsetUnits;
			info.depth_stencil_state.enable_depth_test = key.depthTest;
			info.depth_stencil_state.enable_depth_write = key.depthTest && key.depthWrite;
			info.depth_stencil_state.compare_op = key.depthFunc;
			info.multisample_state.sample_count = s_samples;
			info.target_info.color_target_descriptions = &target;
			info.target_info.num_color_targets = 1;
			info.target_info.depth_stencil_format = s_depthFormat;
			info.target_info.has_depth_stencil_target = true;
			SDL_GPUGraphicsPipeline* made = SDL_CreateGPUGraphicsPipeline(s_device, &info);
			if (!made)
				SDL_Log("render: no pipeline: %s", SDL_GetError());
			return s_pipelines[key] = made;
		}

		SDL_GPUTexture* makeTarget(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, SDL_Point size, SDL_GPUSampleCount samples)
		{
			SDL_GPUTextureCreateInfo info = {};
			info.format = format;
			info.usage = usage;
			info.width = static_cast<Uint32>(size.x);
			info.height = static_cast<Uint32>(size.y);
			info.layer_count_or_depth = info.num_levels = 1;
			info.sample_count = samples;
			return SDL_CreateGPUTexture(s_device, &info);
		}

		bool copyVertices(SDL_GPUCommandBuffer* commands)
		{
			const Uint32 bytes = static_cast<Uint32>(s_frame.vertices.size() * sizeof(Vertex));
			if (bytes > s_vertexBytes)
			{
				SDL_ReleaseGPUBuffer(s_device, s_vertexBuffer);
				SDL_ReleaseGPUTransferBuffer(s_device, s_vertexUpload);
				const SDL_GPUBufferCreateInfo buffer = {SDL_GPU_BUFFERUSAGE_VERTEX, bytes * 2, 0};
				const SDL_GPUTransferBufferCreateInfo upload = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes * 2, 0};
				s_vertexBuffer = SDL_CreateGPUBuffer(s_device, &buffer);
				s_vertexUpload = SDL_CreateGPUTransferBuffer(s_device, &upload);
				s_vertexBytes = s_vertexBuffer && s_vertexUpload ? bytes * 2 : 0; // 0: the next frame tries again
			}
			void* mapped = bytes && s_vertexBytes ? SDL_MapGPUTransferBuffer(s_device, s_vertexUpload, true) : nullptr;
			if (!mapped)
				return false;
			std::memcpy(mapped, s_frame.vertices.data(), bytes);
			SDL_UnmapGPUTransferBuffer(s_device, s_vertexUpload);
			SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
			const SDL_GPUTransferBufferLocation from = {s_vertexUpload, 0};
			const SDL_GPUBufferRegion to = {s_vertexBuffer, 0, bytes};
			SDL_UploadToGPUBuffer(copy, &from, &to, true);
			SDL_EndGPUCopyPass(copy);
			return true;
		}

		// The most samples up to msaa that the device can draw with
		SDL_GPUSampleCount supportedSamples(int msaa)
		{
			for (const SDL_GPUSampleCount samples : {SDL_GPU_SAMPLECOUNT_8, SDL_GPU_SAMPLECOUNT_4, SDL_GPU_SAMPLECOUNT_2})
				if (msaa >= 1 << samples && SDL_GPUTextureSupportsSampleCount(s_device, COLOR_FORMAT, samples) &&
					SDL_GPUTextureSupportsSampleCount(s_device, s_depthFormat, samples))
					return samples;
			return SDL_GPU_SAMPLECOUNT_1;
		}

		// resolve: this pass ends the frame, so s_color gets the picture
		SDL_GPURenderPass* beginPass(SDL_GPUCommandBuffer* commands, const Command& clear, bool resolve)
		{
			SDL_GPUColorTargetInfo color = {};
			color.texture = s_multisampled ? s_multisampled : s_color;
			color.clear_color = clear.color;
			color.load_op = clear.clearColor ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
			color.store_op = SDL_GPU_STOREOP_STORE;
			if (s_multisampled && resolve)
			{
				color.resolve_texture = s_color;
				color.store_op = SDL_GPU_STOREOP_RESOLVE_AND_STORE;
			}
			SDL_GPUDepthStencilTargetInfo depth = {};
			depth.texture = s_depth;
			depth.clear_depth = 1;
			depth.load_op = clear.clearDepth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
			depth.store_op = SDL_GPU_STOREOP_STORE;
			depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
			depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
			SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(commands, &color, 1, &depth);
			const SDL_GPUBufferBinding vertices = {s_vertexBuffer, 0};
			if (s_vertexBuffer)
				SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
			return pass;
		}

		void clearFrame()
		{
			s_frame.vertices.clear();
			s_frame.views.clear();
			s_frame.lightings.clear();
			s_frame.fragments.clear();
			s_frame.commands.clear();
		}

		// Sends the recorded frame to the target and starts an empty one
		void draw(SDL_GPUCommandBuffer* commands)
		{
			const bool hasVertices = copyVertices(commands);
			SDL_GPURenderPass* pass = nullptr;
			const Command* last = nullptr;
			const Command* lastClear = nullptr;
			for (const Command& command : s_frame.commands)
				if (!command.count)
					lastClear = &command;
			for (const Command& command : s_frame.commands)
			{
				if (!command.count || !pass)
				{
					if (pass)
						SDL_EndGPURenderPass(pass);
					pass = beginPass(commands, command, !lastClear || &command >= lastClear);
					last = nullptr;
				}
				SDL_GPUGraphicsPipeline* wanted = command.count && hasVertices ? pipeline(command.pipeline) : nullptr;
				if (!wanted)
					continue;
				if (!last || command.pipeline < last->pipeline || last->pipeline < command.pipeline)
					SDL_BindGPUGraphicsPipeline(pass, wanted);
				if (!last || std::memcmp(command.textures, last->textures, sizeof command.textures) != 0)
					SDL_BindGPUFragmentSamplers(pass, 0, command.textures, 2);
				if (!last || command.view != last->view)
					SDL_PushGPUVertexUniformData(commands, 0, &s_frame.views[command.view], sizeof(ViewBlock));
				if (!last || command.lighting != last->lighting)
					SDL_PushGPUVertexUniformData(commands, 1, &s_frame.lightings[command.lighting], sizeof(LightingBlock));
				if (!last || command.fragment != last->fragment)
					SDL_PushGPUFragmentUniformData(commands, 0, &s_frame.fragments[command.fragment], sizeof(FragmentBlock));
				SDL_SetGPUViewport(pass, &command.viewport);
				SDL_SetGPUScissor(pass, &command.scissor);
				SDL_DrawGPUPrimitives(pass, command.count, 1, command.first, 0);
				last = &command;
			}
			if (pass)
				SDL_EndGPURenderPass(pass);
			clearFrame();
		}

		void submit(SDL_GPUCommandBuffer* commands)
		{
			if (!SDL_SubmitGPUCommandBuffer(commands))
				SDL_Log("render: frame lost: %s", SDL_GetError());
			for (SDL_GPUTexture* texture : s_released)
				SDL_ReleaseGPUTexture(s_device, texture);
			s_released.clear();
		}
	} // namespace

	bool start(SDL_Window* window, int msaa)
	{
		SDL_PropertiesID wanted = SDL_CreateProperties();
#ifdef NDEBUG
		SDL_SetBooleanProperty(wanted, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false); // on by default
#endif
		SDL_SetBooleanProperty(wanted, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
		SDL_SetBooleanProperty(wanted, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
		SDL_SetBooleanProperty(wanted, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN, true);
		// Less than SDL asks for by default, so older cards work
		SDL_SetBooleanProperty(wanted, SDL_PROP_GPU_DEVICE_CREATE_D3D12_ALLOW_FEWER_RESOURCE_SLOTS_BOOLEAN, true);
		SDL_SetBooleanProperty(wanted, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
		SDL_SetBooleanProperty(wanted, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN, false);
		s_device = SDL_CreateGPUDeviceWithProperties(wanted);
		SDL_DestroyProperties(wanted);
		if (!s_device)
			return false;
		if (!SDL_ClaimWindowForGPUDevice(s_device, window))
		{
			SDL_DestroyGPUDevice(s_device);
			s_device = nullptr;
			return false;
		}
		s_window = window;
		s_claimed = true;
		s_vertexShader = makeShader(SDL_GPU_SHADERSTAGE_VERTEX);
		s_fragmentShader = makeShader(SDL_GPU_SHADERSTAGE_FRAGMENT);
		s_depthFormat = SDL_GPUTextureSupportsFormat(s_device, SDL_GPU_TEXTUREFORMAT_D24_UNORM, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)
							? SDL_GPU_TEXTUREFORMAT_D24_UNORM
							: SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
		s_samples = supportedSamples(msaa);
		const int got = s_samples == SDL_GPU_SAMPLECOUNT_1 ? 0 : 1 << s_samples;
		if (got != msaa)
			SDL_Log("render: MSAA %d asked, using %d", msaa, got);
		const unsigned char white[4] = {255, 255, 255, 255};
		s_white = makeTexture(1, 1, white);
		if (s_vertexShader && s_fragmentShader && s_white)
			return true;
		const std::string error = SDL_GetError();
		stop();
		SDL_SetError("%s", error.c_str());
		return false;
	}

	void stop()
	{
		if (!s_device)
			return;
		s_released.insert(s_released.end(), {s_white, s_color, s_depth, s_multisampled});
		for (SDL_GPUTexture* texture : s_released)
			SDL_ReleaseGPUTexture(s_device, texture);
		s_released.clear();
		for (const auto& entry : s_pipelines)
			SDL_ReleaseGPUGraphicsPipeline(s_device, entry.second);
		s_pipelines.clear();
		for (const auto& entry : s_samplers)
			SDL_ReleaseGPUSampler(s_device, entry.second);
		s_samplers.clear();
		SDL_ReleaseGPUShader(s_device, s_vertexShader);
		SDL_ReleaseGPUShader(s_device, s_fragmentShader);
		SDL_ReleaseGPUBuffer(s_device, s_vertexBuffer);
		SDL_ReleaseGPUTransferBuffer(s_device, s_vertexUpload);
		if (s_claimed)
			SDL_ReleaseWindowFromGPUDevice(s_device, s_window);
		s_claimed = false;
		SDL_DestroyGPUDevice(s_device);
		s_device = nullptr;
		s_white = s_color = s_depth = s_multisampled = nullptr;
		s_vertexBuffer = nullptr;
		s_vertexUpload = nullptr;
		s_vertexBytes = 0;
		s_size = {};
		s_frame = {};
	}

	void setVsync(bool vsync)
	{
		s_vsync = vsync;
		if (!s_claimed)
			return;
		SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
		if (!vsync && SDL_WindowSupportsGPUPresentMode(s_device, s_window, SDL_GPU_PRESENTMODE_IMMEDIATE))
			mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
		else if (!vsync && SDL_WindowSupportsGPUPresentMode(s_device, s_window, SDL_GPU_PRESENTMODE_MAILBOX))
			mode = SDL_GPU_PRESENTMODE_MAILBOX;
		SDL_SetGPUSwapchainParameters(s_device, s_window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode);
	}

	void present(bool visible)
	{
		// While SDL's Vulkan driver has a window, it frees released textures only in a submit that asks for the screen, and
		// asking can block while the window is covered. So a hidden window is given back. The others free in every submit.
		if (s_device && visible != s_claimed && std::strcmp(SDL_GetGPUDeviceDriver(s_device), "vulkan") == 0)
		{
			if (visible)
			{
				s_claimed = SDL_ClaimWindowForGPUDevice(s_device, s_window);
				setVsync(s_vsync);
			}
			else
			{
				SDL_ReleaseWindowFromGPUDevice(s_device, s_window);
				s_claimed = false;
			}
		}
		SDL_GPUCommandBuffer* commands = s_device ? SDL_AcquireGPUCommandBuffer(s_device) : nullptr;
		if (!commands)
		{
			clearFrame();
			return;
		}
		draw(commands);
		SDL_GPUTexture* screen = nullptr;
		Uint32 width = 0, height = 0;
		if (visible && s_claimed)
			SDL_WaitAndAcquireGPUSwapchainTexture(commands, s_window, &screen, &width, &height);
		if (screen && s_color) // no screen texture comes while the window is minimised
		{
			SDL_GPUBlitInfo blit = {};
			blit.source.texture = s_color;
			blit.source.w = static_cast<Uint32>(s_size.x);
			blit.source.h = static_cast<Uint32>(s_size.y);
			blit.destination.texture = screen;
			blit.destination.w = width;
			blit.destination.h = height;
			blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
			blit.filter = SDL_GPU_FILTER_NEAREST;
			SDL_BlitGPUTexture(commands, &blit);
		}
		submit(commands);
	}

	std::vector<unsigned char> readFrame(int width, int height)
	{
		std::vector<unsigned char> rgb(static_cast<size_t>(width) * height * 3);
		SDL_GPUCommandBuffer* commands = s_device && s_color ? SDL_AcquireGPUCommandBuffer(s_device) : nullptr;
		if (!commands)
			return rgb;
		draw(commands);
		const Uint32 bytes = static_cast<Uint32>(s_size.x * s_size.y * 4);
		const SDL_GPUTransferBufferCreateInfo info = {SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes, 0};
		SDL_GPUTransferBuffer* download = SDL_CreateGPUTransferBuffer(s_device, &info);
		if (!download)
		{
			submit(commands);
			return rgb;
		}
		SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
		SDL_GPUTextureRegion from = {};
		from.texture = s_color;
		from.w = static_cast<Uint32>(s_size.x);
		from.h = static_cast<Uint32>(s_size.y);
		from.d = 1;
		const SDL_GPUTextureTransferInfo to = {download, 0, 0, 0};
		SDL_DownloadFromGPUTexture(copy, &from, &to);
		SDL_EndGPUCopyPass(copy);
		submit(commands);
		SDL_WaitForGPUIdle(s_device);
		if (const auto* rgba = static_cast<const unsigned char*>(SDL_MapGPUTransferBuffer(s_device, download, false)))
		{
			for (int y = 0; y < std::min(height, s_size.y); ++y)
				for (int x = 0; x < std::min(width, s_size.x); ++x)
					std::memcpy(&rgb[(static_cast<size_t>(y) * width + x) * 3], rgba + (static_cast<size_t>(y) * s_size.x + x) * 4, 3);
			SDL_UnmapGPUTransferBuffer(s_device, download);
		}
		SDL_ReleaseGPUTransferBuffer(s_device, download);
		return rgb;
	}

	Frame& frame()
	{
		return s_frame;
	}

	SDL_Point targetSize()
	{
		SDL_Point size = {};
		if (!s_device || !s_frame.commands.empty() || !SDL_GetWindowSizeInPixels(s_window, &size.x, &size.y))
			return s_size;
		size = {std::max(size.x, 1), std::max(size.y, 1)};
		if (size.x != s_size.x || size.y != s_size.y)
		{
			SDL_ReleaseGPUTexture(s_device, s_color);
			SDL_ReleaseGPUTexture(s_device, s_depth);
			SDL_ReleaseGPUTexture(s_device, s_multisampled);
			const bool msaa = s_samples != SDL_GPU_SAMPLECOUNT_1;
			s_color = makeTarget(COLOR_FORMAT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, size, SDL_GPU_SAMPLECOUNT_1);
			s_depth = makeTarget(s_depthFormat, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, size, s_samples);
			s_multisampled = msaa ? makeTarget(COLOR_FORMAT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, size, s_samples) : nullptr;
			if (!s_color || !s_depth || (msaa && !s_multisampled)) // nothing is recorded, and the next draw tries again
			{
				SDL_Log("render: no %dx%d target: %s", size.x, size.y, SDL_GetError());
				SDL_ReleaseGPUTexture(s_device, s_color);
				SDL_ReleaseGPUTexture(s_device, s_depth);
				SDL_ReleaseGPUTexture(s_device, s_multisampled);
				s_color = s_depth = s_multisampled = nullptr;
				return s_size = {};
			}
			s_size = size;
			Command clear = {};
			clear.clearColor = clear.clearDepth = true;
			s_frame.commands.push_back(clear);
		}
		return s_size;
	}

	SDL_GPUTexture* makeTexture(int width, int height, const unsigned char* rgba)
	{
		if (!s_device || width <= 0 || height <= 0)
			return nullptr;
		SDL_GPUTextureCreateInfo info = {};
		info.format = COLOR_FORMAT;
		info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET; // target: for the smaller levels
		info.width = static_cast<Uint32>(width);
		info.height = static_cast<Uint32>(height);
		info.layer_count_or_depth = info.num_levels = 1;
		for (int side = std::max(width, height); side > 1; side /= 2)
			++info.num_levels;
		SDL_GPUTexture* texture = SDL_CreateGPUTexture(s_device, &info);
		const Uint32 bytes = info.width * info.height * 4;
		const SDL_GPUTransferBufferCreateInfo uploadInfo = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
		SDL_GPUTransferBuffer* upload = SDL_CreateGPUTransferBuffer(s_device, &uploadInfo);
		void* mapped = texture && upload ? SDL_MapGPUTransferBuffer(s_device, upload, false) : nullptr;
		SDL_GPUCommandBuffer* commands = mapped ? SDL_AcquireGPUCommandBuffer(s_device) : nullptr;
		if (!commands)
		{
			SDL_Log("render: no %dx%d texture: %s", width, height, SDL_GetError());
			SDL_ReleaseGPUTransferBuffer(s_device, upload);
			SDL_ReleaseGPUTexture(s_device, texture);
			return nullptr;
		}
		std::memcpy(mapped, rgba, bytes);
		SDL_UnmapGPUTransferBuffer(s_device, upload);
		SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
		const SDL_GPUTextureTransferInfo from = {upload, 0, 0, 0};
		SDL_GPUTextureRegion to = {};
		to.texture = texture;
		to.w = info.width;
		to.h = info.height;
		to.d = 1;
		SDL_UploadToGPUTexture(copy, &from, &to, false);
		SDL_EndGPUCopyPass(copy);
		if (info.num_levels > 1)
			SDL_GenerateMipmapsForGPUTexture(commands, texture);
		SDL_SubmitGPUCommandBuffer(commands);
		SDL_ReleaseGPUTransferBuffer(s_device, upload);
		return texture;
	}

	void releaseTexture(SDL_GPUTexture* texture)
	{
		if (s_device && texture)
			s_released.push_back(texture);
	}

	SDL_GPUTextureSamplerBinding textureBinding(SDL_GPUTexture* texture, const SamplerKey& key)
	{
		SDL_GPUSampler*& sampler = s_samplers[key];
		if (!sampler)
		{
			SDL_GPUSamplerCreateInfo info = {};
			info.min_filter = key.min;
			info.mag_filter = key.mag;
			info.mipmap_mode = key.mip;
			info.address_mode_u = key.wrapS;
			info.address_mode_v = key.wrapT;
			info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
			info.max_lod = key.maxLevel;
			// Keeps a texture sharp on a surface seen from the side, like a wall
			info.enable_anisotropy = key.min == SDL_GPU_FILTER_LINEAR && key.mip == SDL_GPU_SAMPLERMIPMAPMODE_LINEAR && key.maxLevel > 0;
			info.max_anisotropy = 8;
			sampler = SDL_CreateGPUSampler(s_device, &info);
		}
		return {texture ? texture : s_white, sampler};
	}
} // namespace robo::render
