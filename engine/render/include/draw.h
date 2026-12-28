#ifndef ROBO_DRAW_H
#define ROBO_DRAW_H

// Every begin/end block goes to the graphics system as one batch, and only src/draw.cpp knows how (ADR ROBO-018).
// Works like glBegin: set the colour, texture coordinate and normal before the first vertex they apply to. One that a
// block never sets keeps the current OpenGL value, and the last one set stays current after end().
namespace robo::draw
{
	enum Primitive
	{
		LINES,
		QUADS,
		QUAD_STRIP
	};

	void begin(Primitive primitive);
	void color(float r, float g, float b, float a = 1);
	void color(const float* rgba);
	void normal(float x, float y, float z);
	void texCoordf(float u, float v);
	void vertexf(float x, float y, float z);
	void end();

	// Callers mix int and float
	template <class U, class V>
	void texCoord(U u, V v)
	{
		texCoordf(static_cast<float>(u), static_cast<float>(v));
	}
	template <class X, class Y, class Z = int>
	void vertex(X x, Y y, Z z = 0)
	{
		vertexf(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
	}
	inline void vertex(const float* xyz)
	{
		vertexf(xyz[0], xyz[1], xyz[2]);
	}
} // namespace robo::draw

namespace draw = robo::draw;

#endif
