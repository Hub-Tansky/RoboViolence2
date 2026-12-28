#include "draw.h"

#include <glad/gl.h>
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
} // namespace robo::draw
