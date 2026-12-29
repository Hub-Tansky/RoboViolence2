#include "gl_state.h"

#include "gpu.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace
{
	using namespace robo::render;

	struct Matrix
	{
		float m[16]; // column by column
	};

	constexpr Matrix IDENTITY = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};

	Matrix operator*(const Matrix& a, const Matrix& b)
	{
		Matrix out;
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
			{
				float sum = 0;
				for (int k = 0; k < 4; ++k)
					sum += a.m[k * 4 + row] * b.m[column * 4 + k];
				out.m[column * 4 + row] = sum;
			}
		return out;
	}

	enum Cap : unsigned
	{
		TEXTURE_0 = 1 << 0,
		TEXTURE_1 = 1 << 1,
		BLEND = 1 << 2,
		ALPHA_TEST = 1 << 3,
		DEPTH_TEST = 1 << 4,
		CULL_FACE = 1 << 5,
		POLYGON_OFFSET = 1 << 6,
		LIGHTING = 1 << 7,
		COLOR_MATERIAL = 1 << 8,
		FOG = 1 << 9,
		SCISSOR = 1 << 10,
		RESCALE_NORMAL = 1 << 11,
		TEXGEN = 1 << 12,
		LIGHT_0 = 1 << 16
	};

	struct Material
	{
		float ambient[4] = {.2f, .2f, .2f, 1}, diffuse[4] = {.8f, .8f, .8f, 1}, specular[4] = {0, 0, 0, 1}, emission[4] = {0, 0, 0, 1};
		float shininess = 0;
	};

	struct Light
	{
		float position[4], ambient[4], diffuse[4], specular[4];
	};

	// What glPushAttrib saves, by group
	struct State
	{
		unsigned caps = 0;
		// GL_CURRENT_BIT
		float color[4] = {1, 1, 1, 1}, normal[3] = {0, 0, 1}, uv[2] = {};
		// GL_COLOR_BUFFER_BIT
		GLenum blendSource = GL_ONE, blendDestination = GL_ZERO;
		float alphaAbove = -1;
		bool colorWrite = true;
		// GL_DEPTH_BUFFER_BIT
		GLenum depthFunc = GL_LESS;
		bool depthWrite = true;
		// GL_POLYGON_BIT, GL_LINE_BIT
		GLenum cullFace = GL_BACK, polygonMode = GL_FILL;
		float offsetFactor = 0, offsetUnits = 0, lineWidth = 1;
		// GL_LIGHTING_BIT
		Material material;
		Light lights[LIGHTS] = {};
		// GL_TEXTURE_BIT
		int unit = 0;
		GLuint texture[2] = {};
		float maskS[4] = {}, maskT[4] = {};
		// GL_VIEWPORT_BIT, GL_SCISSOR_BIT: from the bottom left corner
		SDL_Rect viewport = {}, scissor = {};
	};

	struct Texture
	{
		SDL_GPUTexture* image = nullptr;
		SamplerKey sampler;
		bool mipmaps = true; // the minifying filter uses the smaller levels
		float lodBias = 0;
	};

	struct Array
	{
		bool enabled = false;
		GLsizei stride = 0;
		const unsigned char* data = nullptr;
	};

	State s_state;
	std::vector<std::pair<GLbitfield, State>> s_saved;
	std::vector<Matrix> s_modelView = {IDENTITY}, s_projection = {IDENTITY}, s_texture = {IDENTITY};
	std::vector<Matrix>* s_matrices = &s_modelView;
	std::map<GLuint, Texture> s_textures;
	GLuint s_lastTexture = 0;
	Array s_positions, s_normals, s_uvs, s_colors;
	SDL_FColor s_clearColor = {};
	float s_fogColor[4] = {}, s_fogStart = 0, s_fogEnd = 1;

	bool on(unsigned caps)
	{
		return s_state.caps & caps;
	}

	unsigned capBit(GLenum cap)
	{
		switch (cap)
		{
			case GL_TEXTURE_2D:
				return s_state.unit ? TEXTURE_1 : TEXTURE_0;
			case GL_BLEND:
				return BLEND;
			case GL_ALPHA_TEST:
				return ALPHA_TEST;
			case GL_DEPTH_TEST:
				return DEPTH_TEST;
			case GL_CULL_FACE:
				return CULL_FACE;
			case GL_POLYGON_OFFSET_FILL:
				return POLYGON_OFFSET;
			case GL_LIGHTING:
				return LIGHTING;
			case GL_COLOR_MATERIAL:
				return COLOR_MATERIAL;
			case GL_FOG:
				return FOG;
			case GL_SCISSOR_TEST:
				return SCISSOR;
			case GL_RESCALE_NORMAL:
				return RESCALE_NORMAL;
			case GL_TEXTURE_GEN_S:
			case GL_TEXTURE_GEN_T:
				return TEXGEN;
			default:
				return cap >= GL_LIGHT0 && cap < GL_LIGHT0 + LIGHTS ? LIGHT_0 << (cap - GL_LIGHT0) : 0;
		}
	}

	template <size_t N>
	void copy(float (&to)[N], const float* from)
	{
		std::copy(from, from + N, to);
	}

	// While GL_COLOR_MATERIAL is on, the current colour is the ambient and diffuse material, and stays it afterwards
	void trackColor()
	{
		if (!on(COLOR_MATERIAL))
			return;
		copy(s_state.material.ambient, s_state.color);
		copy(s_state.material.diffuse, s_state.color);
	}

	Matrix& top()
	{
		return s_matrices->back();
	}

	void multiply(const Matrix& m)
	{
		top() = top() * m;
	}

	SDL_GPUBlendFactor blendFactor(GLenum factor)
	{
		switch (factor)
		{
			case GL_ZERO:
				return SDL_GPU_BLENDFACTOR_ZERO;
			case GL_SRC_COLOR:
				return SDL_GPU_BLENDFACTOR_SRC_COLOR;
			case GL_SRC_ALPHA:
				return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
			case GL_ONE_MINUS_SRC_ALPHA:
				return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
			case GL_DST_ALPHA:
				return SDL_GPU_BLENDFACTOR_DST_ALPHA;
			case GL_DST_COLOR:
				return SDL_GPU_BLENDFACTOR_DST_COLOR;
			default:
				return SDL_GPU_BLENDFACTOR_ONE;
		}
	}

	SDL_GPUCompareOp compareOp(GLenum func)
	{
		switch (func)
		{
			case GL_EQUAL:
				return SDL_GPU_COMPAREOP_EQUAL;
			case GL_LEQUAL:
				return SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
			case GL_GREATER:
				return SDL_GPU_COMPAREOP_GREATER;
			case GL_ALWAYS:
				return SDL_GPU_COMPAREOP_ALWAYS;
			default:
				return SDL_GPU_COMPAREOP_LESS;
		}
	}

	// Inverse transpose of the model view's 3x3 part
	void normalMatrix(float (&out)[16])
	{
		const float* m = s_modelView.back().m;
		const auto cofactor = [m](int column, int row)
		{
			const int c1 = (column + 1) % 3, c2 = (column + 2) % 3, r1 = (row + 1) % 3, r2 = (row + 2) % 3;
			return m[c1 * 4 + r1] * m[c2 * 4 + r2] - m[c1 * 4 + r2] * m[c2 * 4 + r1];
		};
		const float determinant = m[0] * cofactor(0, 0) + m[1] * cofactor(0, 1) + m[2] * cofactor(0, 2);
		float scale = determinant != 0 ? 1 / determinant : 0;
		if (on(RESCALE_NORMAL)) // by the length of the inverse's third row
		{
			const float x = cofactor(2, 0) * scale, y = cofactor(2, 1) * scale, z = cofactor(2, 2) * scale;
			const float length = std::sqrt(x * x + y * y + z * z);
			scale = length > 0 ? scale / length : scale;
		}
		for (int column = 0; column < 3; ++column)
			for (int row = 0; row < 3; ++row)
				out[column * 4 + row] = cofactor(column, row) * scale;
		out[15] = 1;
	}

	// Appends the block unless it equals the last one; returns its index
	template <class Block>
	size_t append(std::vector<Block>& blocks, const Block& block)
	{
		if (blocks.empty() || std::memcmp(&blocks.back(), &block, sizeof block) != 0)
			blocks.push_back(block);
		return blocks.size() - 1;
	}

	ViewBlock viewBlock()
	{
		ViewBlock out = {};
		copy(out.projection, s_projection.back().m);
		copy(out.maskS, s_state.maskS);
		copy(out.maskT, s_state.maskT);
		return out;
	}

	LightingBlock lightingBlock()
	{
		LightingBlock out = {};
		if (!on(LIGHTING))
			return out;
		out.lit = 1;
		out.colorMaterial = on(COLOR_MATERIAL);
		copy(out.ambient, s_state.material.ambient);
		copy(out.diffuse, s_state.material.diffuse);
		copy(out.specular, s_state.material.specular);
		copy(out.emission, s_state.material.emission);
		out.shininess = s_state.material.shininess;
		for (int i = 0; i < LIGHTS; ++i)
		{
			if (!on(LIGHT_0 << i))
				continue;
			auto& light = out.lights[out.lightCount++];
			copy(light.position, s_state.lights[i].position);
			copy(light.ambient, s_state.lights[i].ambient);
			copy(light.diffuse, s_state.lights[i].diffuse);
			copy(light.specular, s_state.lights[i].specular);
		}
		return out;
	}

	const Texture* boundTexture(int unit)
	{
		const auto found = on(unit ? TEXTURE_1 : TEXTURE_0) ? s_textures.find(s_state.texture[unit]) : s_textures.end();
		return found != s_textures.end() && found->second.image ? &found->second : nullptr;
	}

	SDL_GPUTextureSamplerBinding binding(const Texture* texture)
	{
		if (!texture)
			return textureBinding(nullptr, {});
		SamplerKey sampler = texture->sampler;
		if (!texture->mipmaps)
			sampler.maxLevel = 0;
		return textureBinding(texture->image, sampler);
	}

	// From OpenGL's bottom left corner to the top left one
	SDL_Rect flipped(const SDL_Rect& r, int height)
	{
		return {r.x, height - r.y - r.h, r.w, r.h};
	}

	// The next draw needs nothing new, so both go as one
	bool continues(const Command& last, const Command& next)
	{
		return last.count && last.first + last.count == next.first && last.pipeline.tie() == next.pipeline.tie() &&
			   std::memcmp(last.textures, next.textures, sizeof last.textures) == 0 && last.view == next.view &&
			   last.lighting == next.lighting && last.fragment == next.fragment &&
			   std::memcmp(&last.viewport, &next.viewport, sizeof last.viewport) == 0 && SDL_RectsEqual(&last.scissor, &next.scissor);
	}

	void record(size_t first, SDL_GPUPrimitiveType primitive, bool polygons)
	{
		const SDL_Point size = targetSize();
		Frame& f = frame();
		Command command = {};
		command.first = static_cast<Uint32>(first);
		command.count = static_cast<Uint32>(f.vertices.size() - first);
		if (!command.count || !size.x)
			return;

		PipelineKey& p = command.pipeline;
		p.primitive = primitive;
		p.fill = polygons && s_state.polygonMode == GL_LINE ? SDL_GPU_FILLMODE_LINE : SDL_GPU_FILLMODE_FILL;
		p.cull = !polygons || !on(CULL_FACE) ? SDL_GPU_CULLMODE_NONE : s_state.cullFace == GL_FRONT ? SDL_GPU_CULLMODE_FRONT
																									: SDL_GPU_CULLMODE_BACK;
		p.blend = on(BLEND);
		p.source = blendFactor(p.blend ? s_state.blendSource : GL_ONE);
		p.destination = blendFactor(p.blend ? s_state.blendDestination : GL_ZERO);
		p.colorWrite = s_state.colorWrite;
		p.depthTest = on(DEPTH_TEST);
		p.depthWrite = p.depthTest && s_state.depthWrite;
		p.depthFunc = compareOp(s_state.depthFunc);
		if (polygons && on(POLYGON_OFFSET))
		{
			p.offsetFactor = s_state.offsetFactor;
			p.offsetUnits = s_state.offsetUnits;
		}

		const Texture* image = boundTexture(0);
		command.textures[0] = binding(image);
		command.textures[1] = binding(on(TEXGEN) ? boundTexture(1) : nullptr);
		command.view = append(f.views, viewBlock());
		command.lighting = append(f.lightings, lightingBlock());
		FragmentBlock fragment = {};
		if (on(FOG))
		{
			copy(fragment.fogColor, s_fogColor);
			fragment.fogColor[3] = 1;
			fragment.fogStart = s_fogStart;
			fragment.fogEnd = s_fogEnd;
		}
		fragment.alphaAbove = on(ALPHA_TEST) ? s_state.alphaAbove : -1;
		fragment.lodBias = image ? image->lodBias : 0;
		command.fragment = append(f.fragments, fragment);

		const SDL_Rect view = flipped(s_state.viewport, size.y);
		command.viewport = {(float)view.x, (float)view.y, (float)view.w, (float)view.h, 0, 1};
		const SDL_Rect all = {0, 0, size.x, size.y}, cut = flipped(s_state.scissor, size.y);
		command.scissor = all;
		if (on(SCISSOR) && !SDL_GetRectIntersection(&all, &cut, &command.scissor))
		{
			f.vertices.resize(first);
			return;
		}
		if (!f.commands.empty() && continues(f.commands.back(), command))
			f.commands.back().count += command.count;
		else
			f.commands.push_back(command);
	}

	// Reads vertices from the client arrays, or the current value where an array is off, and moves them to eye space.
	// Every vertex on screen passes here each frame, so it is one plain loop.
	void fetch(int first, int count, std::vector<Vertex>& out)
	{
		const auto source = [first](const Array& array, const float* current)
		{
			struct Source
			{
				const unsigned char* data;
				size_t stride;
			};
			return array.enabled ? Source{array.data + static_cast<ptrdiff_t>(first) * array.stride, static_cast<size_t>(array.stride)}
								 : Source{reinterpret_cast<const unsigned char*>(current), 0};
		};
		auto position = source(s_positions, nullptr), normal = source(s_normals, s_state.normal);
		auto uv = source(s_uvs, s_state.uv), color = source(s_colors, s_state.color);
		const Matrix m = s_modelView.back(), t = s_texture.back();
		Matrix n = {};
		if (on(LIGHTING))
			normalMatrix(n.m);

		const size_t start = out.size();
		out.resize(start + count);
		Vertex* v = out.data() + start;
		for (int i = 0; i < count; ++i, ++v)
		{
			float p[3], q[3], st[2];
			std::memcpy(p, position.data + i * position.stride, sizeof p);
			std::memcpy(q, normal.data + i * normal.stride, sizeof q);
			std::memcpy(st, uv.data + i * uv.stride, sizeof st);
			std::memcpy(v->color, color.data + i * color.stride, sizeof v->color);
			for (int row = 0; row < 3; ++row)
			{
				v->position[row] = m.m[row] * p[0] + m.m[4 + row] * p[1] + m.m[8 + row] * p[2] + m.m[12 + row];
				v->normal[row] = n.m[row] * q[0] + n.m[4 + row] * q[1] + n.m[8 + row] * q[2];
			}
			for (int row = 0; row < 2; ++row)
				v->uv[row] = t.m[row] * st[0] + t.m[4 + row] * st[1] + t.m[12 + row];
		}
	}

	// SDL_GPU draws lines one pixel wide only. A wider one becomes a quad: OpenGL widens a line along the screen axis it
	// runs less along.
	void addWideLine(const Vertex& a, const Vertex& b, std::vector<Vertex>& out)
	{
		const float* p = s_projection.back().m;
		const auto clipW = [p](const Vertex& v)
		{ return p[3] * v.position[0] + p[7] * v.position[1] + p[11] * v.position[2] + p[15]; };
		const float wa = clipW(a), wb = clipW(b);
		if (wa <= 0 || wb <= 0) // behind the camera
			return;
		// Pixels per eye unit; the game's projections have no skew
		const float pixels[2] = {p[0] * static_cast<float>(s_state.viewport.w) / 2, p[5] * static_cast<float>(s_state.viewport.h) / 2};
		const float dx = (b.position[0] / wb - a.position[0] / wa) * pixels[0], dy = (b.position[1] / wb - a.position[1] / wa) * pixels[1];
		const int axis = std::fabs(dx) >= std::fabs(dy) ? 1 : 0;
		const float half = s_state.lineWidth / 2 / pixels[axis];
		Vertex corners[4] = {a, b, b, a};
		corners[0].position[axis] -= half * wa;
		corners[1].position[axis] -= half * wb;
		corners[2].position[axis] += half * wb;
		corners[3].position[axis] += half * wa;
		for (const int i : {0, 1, 2, 0, 2, 3})
			out.push_back(corners[i]);
	}

	void addLines(GLenum mode, const std::vector<Vertex>& in, std::vector<Vertex>& out)
	{
		const size_t step = mode == GL_LINES ? 2 : 1;
		const bool wide = s_state.lineWidth > 1;
		const auto add = [&](const Vertex& a, const Vertex& b)
		{
			if (wide)
				addWideLine(a, b, out);
			else
				out.insert(out.end(), {a, b});
		};
		for (size_t i = 0; i + 1 < in.size(); i += step)
			add(in[i], in[i + 1]);
		if (mode == GL_LINE_LOOP && in.size() > 2)
			add(in.back(), in.front());
	}

	// MSAA would smear a menu's one pixel lines and box edges over two pixels. Moving an upright rectangle's edges to the
	// pixel edges covers the same pixels as no MSAA, and moving uv along keeps the image in place.
	void snapToPixels(Vertex (&quad)[4])
	{
		const float* p = s_projection.back().m;
		if (p[3] != 0 || p[7] != 0 || p[11] != 0) // perspective: the game world
			return;
		const auto same = [&quad](int a, int b, int axis)
		{ return std::fabs(quad[a].position[axis] - quad[b].position[axis]) < 0.0001f; };
		const int across = same(0, 1, 0) ? 0 : 1; // the axis that the edge from corner 0 to corner 3 runs along
		if (!same(0, 1, across) || !same(2, 3, across) || !same(0, 3, 1 - across) || !same(1, 2, 1 - across))
			return;
		const Vertex old[4] = {quad[0], quad[1], quad[2], quad[3]};
		const float size[2] = {static_cast<float>(s_state.viewport.w), static_cast<float>(s_state.viewport.h)};
		for (int axis = 0; axis < 2; ++axis)
		{
			const Vertex& end = old[axis == across ? 3 : 1];
			const float length = end.position[axis] - old[0].position[axis];
			const float scale = p[axis * 5] * size[axis] / 2 * (axis ? -1.f : 1.f); // pixels per eye unit, y down
			const float origin = (axis ? 1 - p[13] : 1 + p[12]) * size[axis] / 2;
			if (length == 0 || scale == 0)
				continue;
			for (int i = 0; i < 4; ++i)
			{
				// A pixel is covered when its middle is
				const float to = (std::ceil(old[i].position[axis] * scale + origin - 0.5f) - origin) / scale;
				const float part = (to - old[i].position[axis]) / length;
				quad[i].position[axis] = to;
				for (int k = 0; k < 2; ++k)
					quad[i].uv[k] += part * (end.uv[k] - old[0].uv[k]);
			}
		}
	}

	// Everything with faces but GL_TRIANGLES
	void addFaces(GLenum mode, const std::vector<Vertex>& in, std::vector<Vertex>& out)
	{
		const auto add = [&](size_t a, size_t b, size_t c)
		{ out.insert(out.end(), {in[a], in[b], in[c]}); };
		const auto quad = [&](size_t a, size_t b, size_t c, size_t d)
		{
			add(a, b, d);
			add(b, c, d);
		};
		if (mode == GL_TRIANGLE_FAN)
			for (size_t i = 2; i < in.size(); ++i)
				add(0, i - 1, i);
		else if (mode == GL_QUADS)
			for (size_t i = 3; i < in.size(); i += 4)
			{
				Vertex q[4] = {in[i - 3], in[i - 2], in[i - 1], in[i]};
				snapToPixels(q);
				out.insert(out.end(), {q[0], q[1], q[3], q[1], q[2], q[3]});
			}
		else // GL_QUAD_STRIP
			for (size_t i = 3; i < in.size(); i += 2)
				quad(i - 3, i - 2, i, i - 1);
	}

	Texture* editedTexture()
	{
		const auto found = s_textures.find(s_state.texture[s_state.unit]);
		return found != s_textures.end() ? &found->second : nullptr;
	}

	void setPointer(Array& array, GLint size, GLsizei stride, const void* data)
	{
		array.stride = stride ? stride : size * static_cast<GLsizei>(sizeof(float));
		array.data = static_cast<const unsigned char*>(data);
	}

	Array* clientArray(GLenum name)
	{
		switch (name)
		{
			case GL_VERTEX_ARRAY:
				return &s_positions;
			case GL_NORMAL_ARRAY:
				return &s_normals;
			case GL_COLOR_ARRAY:
				return &s_colors;
			default:
				return &s_uvs;
		}
	}
} // namespace

void glEnable(GLenum cap)
{
	s_state.caps |= capBit(cap);
	trackColor();
}

void glDisable(GLenum cap)
{
	s_state.caps &= ~capBit(cap);
}

void glPushAttrib(GLbitfield mask)
{
	s_saved.emplace_back(mask, s_state);
}

void glPopAttrib()
{
	if (s_saved.empty())
		return;
	const GLbitfield mask = s_saved.back().first;
	const State& old = s_saved.back().second;
	State& now = s_state;
	unsigned caps = 0;
	if (mask & GL_ENABLE_BIT)
		caps = ~0u;
	if (mask & GL_CURRENT_BIT)
	{
		copy(now.color, old.color);
		copy(now.normal, old.normal);
		copy(now.uv, old.uv);
	}
	if (mask & GL_COLOR_BUFFER_BIT)
	{
		caps |= BLEND | ALPHA_TEST;
		now.blendSource = old.blendSource;
		now.blendDestination = old.blendDestination;
		now.alphaAbove = old.alphaAbove;
		now.colorWrite = old.colorWrite;
	}
	if (mask & GL_DEPTH_BUFFER_BIT)
	{
		caps |= DEPTH_TEST;
		now.depthFunc = old.depthFunc;
		now.depthWrite = old.depthWrite;
	}
	if (mask & GL_POLYGON_BIT)
	{
		caps |= CULL_FACE | POLYGON_OFFSET;
		now.cullFace = old.cullFace;
		now.polygonMode = old.polygonMode;
		now.offsetFactor = old.offsetFactor;
		now.offsetUnits = old.offsetUnits;
	}
	if (mask & GL_LINE_BIT)
		now.lineWidth = old.lineWidth;
	if (mask & GL_LIGHTING_BIT)
	{
		caps |= LIGHTING | COLOR_MATERIAL | (LIGHT_0 * ((1u << LIGHTS) - 1));
		now.material = old.material;
		std::copy(old.lights, old.lights + LIGHTS, now.lights);
	}
	if (mask & GL_TEXTURE_BIT)
	{
		caps |= TEXTURE_0 | TEXTURE_1 | TEXGEN;
		now.unit = old.unit;
		std::copy(old.texture, old.texture + 2, now.texture);
		copy(now.maskS, old.maskS);
		copy(now.maskT, old.maskT);
	}
	if (mask & GL_VIEWPORT_BIT)
		now.viewport = old.viewport;
	if (mask & GL_SCISSOR_BIT)
	{
		caps |= SCISSOR;
		now.scissor = old.scissor;
	}
	now.caps = (now.caps & ~caps) | (old.caps & caps);
	trackColor();
	s_saved.pop_back();
}

void glColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{
	const float color[4] = {r, g, b, a};
	glColor4fv(color);
}

void glColor4fv(const GLfloat* rgba)
{
	copy(s_state.color, rgba);
	trackColor();
}

void glColor3f(GLfloat r, GLfloat g, GLfloat b)
{
	glColor4f(r, g, b, 1);
}

void glColor3fv(const GLfloat* rgb)
{
	glColor4f(rgb[0], rgb[1], rgb[2], 1);
}

void glNormal3fv(const GLfloat* normal)
{
	copy(s_state.normal, normal);
}

void glTexCoord2fv(const GLfloat* uv)
{
	copy(s_state.uv, uv);
}

void glMatrixMode(GLenum mode)
{
	s_matrices = mode == GL_PROJECTION ? &s_projection : mode == GL_TEXTURE ? &s_texture
																			: &s_modelView;
}

void glPushMatrix()
{
	const Matrix copied = top();
	s_matrices->push_back(copied);
}

void glPopMatrix()
{
	if (s_matrices->size() > 1)
		s_matrices->pop_back();
}

void glLoadIdentity()
{
	top() = IDENTITY;
}

void glMultMatrixf(const GLfloat* m)
{
	Matrix matrix;
	copy(matrix.m, m);
	multiply(matrix);
}

void glMultMatrixd(const GLdouble* m)
{
	Matrix matrix;
	std::transform(m, m + 16, matrix.m, [](double value)
				   { return static_cast<float>(value); });
	multiply(matrix);
}

void glTranslatef(GLfloat x, GLfloat y, GLfloat z)
{
	multiply({{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1}});
}

void glScalef(GLfloat x, GLfloat y, GLfloat z)
{
	multiply({{x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 1}});
}

void glRotatef(GLfloat degrees, GLfloat x, GLfloat y, GLfloat z)
{
	const float length = std::sqrt(x * x + y * y + z * z);
	if (length == 0)
		return;
	x /= length;
	y /= length;
	z /= length;
	const float angle = degrees * 3.14159265358979f / 180, c = std::cos(angle), s = std::sin(angle), k = 1 - c;
	multiply({{x * x * k + c, y * x * k + z * s, x * z * k - y * s, 0,
			   x * y * k - z * s, y * y * k + c, y * z * k + x * s, 0,
			   x * z * k + y * s, y * z * k - x * s, z * z * k + c, 0,
			   0, 0, 0, 1}});
}

void glOrtho(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar)
{
	const double matrix[16] = {2 / (right - left), 0, 0, 0,
							   0, 2 / (top - bottom), 0, 0,
							   0, 0, -2 / (zFar - zNear), 0,
							   -(right + left) / (right - left), -(top + bottom) / (top - bottom), -(zFar + zNear) / (zFar - zNear), 1};
	glMultMatrixd(matrix);
}

void glGetFloatv(GLenum name, GLfloat* out)
{
	if (name == GL_CURRENT_COLOR)
		std::copy(s_state.color, s_state.color + 4, out);
	else if (name == GL_MODELVIEW_MATRIX)
		std::copy(s_modelView.back().m, s_modelView.back().m + 16, out);
}

void glGetDoublev(GLenum name, GLdouble* out)
{
	const Matrix& matrix = (name == GL_PROJECTION_MATRIX ? s_projection : s_modelView).back();
	std::copy(matrix.m, matrix.m + 16, out);
}

void glGetIntegerv(GLenum name, GLint* out)
{
	const SDL_Rect& view = s_state.viewport;
	if (name == GL_VIEWPORT)
		out[0] = view.x, out[1] = view.y, out[2] = view.w, out[3] = view.h;
}

void glClear(GLbitfield mask)
{
	if (!targetSize().x)
		return;
	Command command = {};
	command.clearColor = mask & GL_COLOR_BUFFER_BIT;
	command.clearDepth = mask & GL_DEPTH_BUFFER_BIT;
	command.color = s_clearColor;
	frame().commands.push_back(command);
}

void glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{
	s_clearColor = {r, g, b, a};
}

void glViewport(GLint x, GLint y, GLsizei width, GLsizei height)
{
	s_state.viewport = {x, y, width, height};
}

void glScissor(GLint x, GLint y, GLsizei width, GLsizei height)
{
	s_state.scissor = {x, y, width, height};
}

void glBlendFunc(GLenum source, GLenum destination)
{
	s_state.blendSource = source;
	s_state.blendDestination = destination;
}

void glAlphaFunc(GLenum func, GLfloat reference)
{
	s_state.alphaAbove = func == GL_GREATER ? reference : -1; // the game uses GL_GREATER and GL_ALWAYS
}

void glColorMask(GLboolean r, GLboolean, GLboolean, GLboolean)
{
	s_state.colorWrite = r; // the game sets all four alike
}

void glDepthFunc(GLenum func)
{
	s_state.depthFunc = func;
}

void glDepthMask(GLboolean write)
{
	s_state.depthWrite = write;
}

void glCullFace(GLenum face)
{
	s_state.cullFace = face;
}

void glPolygonMode(GLenum, GLenum mode)
{
	s_state.polygonMode = mode;
}

void glPolygonOffset(GLfloat factor, GLfloat units)
{
	s_state.offsetFactor = factor;
	s_state.offsetUnits = units;
}

void glLineWidth(GLfloat width)
{
	s_state.lineWidth = width;
}

void glFogf(GLenum name, GLfloat value)
{
	(name == GL_FOG_START ? s_fogStart : s_fogEnd) = value;
}

void glFogfv(GLenum, const GLfloat* value)
{
	copy(s_fogColor, value);
}

void glLightfv(GLenum light, GLenum name, const GLfloat* value)
{
	if (light < GL_LIGHT0 || light >= GL_LIGHT0 + LIGHTS)
		return;
	Light& target = s_state.lights[light - GL_LIGHT0];
	if (name == GL_POSITION)
	{
		const float* m = s_modelView.back().m;
		for (int row = 0; row < 4; ++row)
			target.position[row] = m[row] * value[0] + m[4 + row] * value[1] + m[8 + row] * value[2] + m[12 + row] * value[3];
	}
	else
		copy(name == GL_AMBIENT ? target.ambient : name == GL_DIFFUSE ? target.diffuse
																	  : target.specular,
			 value);
}

void glMaterialfv(GLenum, GLenum name, const GLfloat* value)
{
	Material& material = s_state.material;
	if (name == GL_SPECULAR)
		copy(material.specular, value);
	else if (name == GL_EMISSION)
		copy(material.emission, value);
	else if (!on(COLOR_MATERIAL))
		copy(name == GL_AMBIENT ? material.ambient : material.diffuse, value);
}

void glMateriali(GLenum, GLenum, GLint value)
{
	s_state.material.shininess = static_cast<float>(value);
}

void glActiveTexture(GLenum unit)
{
	s_state.unit = unit == GL_TEXTURE1 ? 1 : 0;
}

void glBindTexture(GLenum, GLuint texture)
{
	s_state.texture[s_state.unit] = texture;
}

void glGenTextures(GLsizei count, GLuint* textures)
{
	for (int i = 0; i < count; ++i)
	{
		textures[i] = ++s_lastTexture;
		s_textures[textures[i]] = {};
	}
}

void glDeleteTextures(GLsizei count, const GLuint* textures)
{
	for (int i = 0; i < count; ++i)
	{
		const auto found = s_textures.find(textures[i]);
		if (found == s_textures.end())
			continue;
		releaseTexture(found->second.image);
		s_textures.erase(found);
	}
}

void glTexParameteri(GLenum, GLenum name, GLenum value)
{
	Texture* texture = editedTexture();
	if (!texture)
		return;
	SamplerKey& sampler = texture->sampler;
	const SDL_GPUSamplerAddressMode wrap = value == GL_REPEAT ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
	switch (name)
	{
		case GL_TEXTURE_MAG_FILTER:
			sampler.mag = value == GL_NEAREST ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
			break;
		case GL_TEXTURE_MIN_FILTER:
			sampler.min = value == GL_NEAREST || value == GL_NEAREST_MIPMAP_NEAREST ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
			sampler.mip = value == GL_LINEAR_MIPMAP_LINEAR ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
			texture->mipmaps = value != GL_NEAREST && value != GL_LINEAR;
			break;
		case GL_TEXTURE_WRAP_S:
			sampler.wrapS = wrap;
			break;
		case GL_TEXTURE_WRAP_T:
			sampler.wrapT = wrap;
			break;
		case GL_TEXTURE_MAX_LEVEL:
			sampler.maxLevel = static_cast<float>(value);
			break;
		default:
			break;
	}
}

void glTexParameterf(GLenum, GLenum, GLfloat value)
{
	if (Texture* texture = editedTexture())
		texture->lodBias = value;
}

void glTexGenfv(GLenum coordinate, GLenum, const GLfloat* plane)
{
	// The plane is given in the space of the current model view and kept in eye space: plane * inverse. The inverse's
	// 3x3 part is the transposed normal matrix.
	float normal[16] = {};
	const unsigned caps = s_state.caps;
	s_state.caps &= ~RESCALE_NORMAL;
	normalMatrix(normal);
	s_state.caps = caps;
	const float* m = s_modelView.back().m;
	float* out = coordinate == GL_S ? s_state.maskS : s_state.maskT;
	out[3] = plane[3];
	for (int row = 0; row < 3; ++row)
	{
		out[row] = normal[row] * plane[0] + normal[4 + row] * plane[1] + normal[8 + row] * plane[2];
		out[3] -= out[row] * m[12 + row];
	}
}

void glTexImage2D(GLenum, GLint, GLint, GLsizei width, GLsizei height, GLint, GLenum format, GLenum, const void* pixels)
{
	Texture* texture = editedTexture();
	if (!texture || !pixels)
		return;
	const int channels = format == GL_RGBA ? 4 : format == GL_RGB ? 3
																  : 1;
	const auto* in = static_cast<const unsigned char*>(pixels);
	std::vector<unsigned char> rgba(static_cast<size_t>(width) * height * 4, 255);
	for (size_t i = 0; i < rgba.size(); i += 4, in += channels)
		for (int c = 0; c < std::max(channels, 3); ++c)
			rgba[i + c] = in[std::min(c, channels - 1)];
	releaseTexture(texture->image);
	texture->image = makeTexture(width, height, rgba.data());
}

void glEnableClientState(GLenum array)
{
	clientArray(array)->enabled = true;
}

void glDisableClientState(GLenum array)
{
	clientArray(array)->enabled = false;
}

void glVertexPointer(GLint size, GLenum, GLsizei stride, const void* data)
{
	setPointer(s_positions, size, stride, data);
}

void glNormalPointer(GLenum, GLsizei stride, const void* data)
{
	setPointer(s_normals, 3, stride, data);
}

void glTexCoordPointer(GLint size, GLenum, GLsizei stride, const void* data)
{
	setPointer(s_uvs, size, stride, data);
}

void glColorPointer(GLint size, GLenum, GLsizei stride, const void* data)
{
	setPointer(s_colors, size, stride, data);
}

void glDrawArrays(GLenum mode, GLint first, GLsizei count)
{
	if (!s_positions.enabled)
		return;
	std::vector<Vertex>& out = frame().vertices;
	const size_t start = out.size();
	const bool lines = mode == GL_LINES || mode == GL_LINE_LOOP || mode == GL_LINE_STRIP;
	if (mode == GL_TRIANGLES)
		fetch(first, count - count % 3, out);
	else
	{
		static std::vector<Vertex> in;
		in.clear();
		fetch(first, count, in);
		if (lines)
			addLines(mode, in, out);
		else
			addFaces(mode, in, out);
	}
	record(start, lines && s_state.lineWidth <= 1 ? SDL_GPU_PRIMITIVETYPE_LINELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, !lines);
}
