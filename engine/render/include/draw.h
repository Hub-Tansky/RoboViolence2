#ifndef ROBO_DRAW_H
#define ROBO_DRAW_H

// Every begin/end block goes to the graphics system as one batch, and only src/draw.cpp knows how (ADR ROBO-018).
// Set the colour, texture coordinate and normal before the first vertex they apply to. One that a
// block never sets keeps the current one, and the last one set stays current after end().
// Inside a block set them only through draw::, a direct graphics call applies to the whole block.
namespace robo::draw
{
	enum Primitive
	{
		LINES,
		LINE_LOOP,
		LINE_STRIP,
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

	// Around the origin, poles on z, with normals; the texture wraps once around z
	void sphere(float radius, int slices, int stacks);
	void sphereWire(float radius, int slices, int stacks);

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
