#include "draw.h"

#include "gl_state.h"

#include <cmath>
#include <vector>

namespace robo::draw
{
	namespace
	{
		struct Vertex
		{
			float position[3];
			float texCoord[2];
			float normal[3];
			float color[4];
		};

		std::vector<Vertex> s_vertices;
		Vertex s_current;
		GLenum s_mode;
		bool s_hasTexCoord, s_hasNormal, s_hasColor;

		constexpr float PI = 3.14159265f;

		void sphereVertex(float radius, int slice, int slices, int stack, int stacks)
		{
			const float around = slice == slices ? 0 : 2 * PI * slice / slices; // the seam closes exactly
			const float down = PI * stack / stacks;
			const float ring = stack == 0 || stack == stacks ? 0 : std::sin(down);
			const float x = std::sin(around) * ring, y = std::cos(around) * ring, z = std::cos(down);
			normal(x, y, z);
			texCoord(1 - static_cast<float>(slice) / slices, 1 - static_cast<float>(stack) / stacks);
			vertex(x * radius, y * radius, z * radius);
		}
	} // namespace

	void begin(Primitive primitive)
	{
		static constexpr GLenum MODES[] = {GL_LINES, GL_LINE_LOOP, GL_LINE_STRIP, GL_QUADS, GL_QUAD_STRIP}; // by Primitive
		s_mode = MODES[primitive];
		s_vertices.clear();
		s_current = {};
		s_hasTexCoord = s_hasNormal = s_hasColor = false;
	}

	void color(float r, float g, float b, float a)
	{
		s_current.color[0] = r;
		s_current.color[1] = g;
		s_current.color[2] = b;
		s_current.color[3] = a;
		s_hasColor = true;
	}

	void color(const float* rgba)
	{
		color(rgba[0], rgba[1], rgba[2], rgba[3]);
	}

	void normal(float x, float y, float z)
	{
		s_current.normal[0] = x;
		s_current.normal[1] = y;
		s_current.normal[2] = z;
		s_hasNormal = true;
	}

	void texCoordf(float u, float v)
	{
		s_current.texCoord[0] = u;
		s_current.texCoord[1] = v;
		s_hasTexCoord = true;
	}

	void vertexf(float x, float y, float z)
	{
		s_current.position[0] = x;
		s_current.position[1] = y;
		s_current.position[2] = z;
		s_vertices.push_back(s_current);
	}

	void end()
	{
		if (s_vertices.empty())
			return;
		const Vertex& first = s_vertices.front();
		glEnableClientState(GL_VERTEX_ARRAY);
		glVertexPointer(3, GL_FLOAT, sizeof(Vertex), first.position);
		if (s_hasTexCoord)
		{
			glEnableClientState(GL_TEXTURE_COORD_ARRAY);
			glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), first.texCoord);
		}
		if (s_hasNormal)
		{
			glEnableClientState(GL_NORMAL_ARRAY);
			glNormalPointer(GL_FLOAT, sizeof(Vertex), first.normal);
		}
		if (s_hasColor)
		{
			glEnableClientState(GL_COLOR_ARRAY);
			glColorPointer(4, GL_FLOAT, sizeof(Vertex), first.color);
		}
		glDrawArrays(s_mode, 0, static_cast<GLsizei>(s_vertices.size()));
		glDisableClientState(GL_VERTEX_ARRAY);
		// GL leaves the current value of an array undefined after the draw
		if (s_hasTexCoord)
		{
			glDisableClientState(GL_TEXTURE_COORD_ARRAY);
			glTexCoord2fv(s_current.texCoord);
		}
		if (s_hasNormal)
		{
			glDisableClientState(GL_NORMAL_ARRAY);
			glNormal3fv(s_current.normal);
		}
		if (s_hasColor)
		{
			glDisableClientState(GL_COLOR_ARRAY);
			glColor4fv(s_current.color);
		}
	}

	void sphere(float radius, int slices, int stacks)
	{
		for (int stack = 0; stack < stacks; ++stack)
		{
			begin(QUAD_STRIP);
			for (int slice = 0; slice <= slices; ++slice)
			{
				sphereVertex(radius, slice, slices, stack + 1, stacks);
				sphereVertex(radius, slice, slices, stack, stacks);
			}
			end();
		}
	}

	void sphereWire(float radius, int slices, int stacks)
	{
		for (int stack = 1; stack < stacks; ++stack)
		{
			begin(LINE_LOOP);
			for (int slice = 0; slice < slices; ++slice)
				sphereVertex(radius, slice, slices, stack, stacks);
			end();
		}
		for (int slice = 0; slice < slices; ++slice)
		{
			begin(LINE_STRIP);
			for (int stack = 0; stack <= stacks; ++stack)
				sphereVertex(radius, slice, slices, stack, stacks);
			end();
		}
	}
} // namespace robo::draw
