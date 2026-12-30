#ifndef ROBO_RENDER_GL_STATE_H
#define ROBO_RENDER_GL_STATE_H

// The part of the fixed-function OpenGL 2.1 interface the game draws with, implemented on SDL_GPU (ADR ROBO-441). Names,
// values and meaning are OpenGL's, except GL_TEXTURE_SEAMLESS; anything the game doesn't use is left out. C++ linkage, so
// a real libGL never clashes.

using GLenum = unsigned int;
using GLbitfield = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLboolean = unsigned char;
using GLfloat = float;
using GLdouble = double;

constexpr GLboolean GL_FALSE = 0;
constexpr GLboolean GL_TRUE = 1;
constexpr GLbitfield GL_CURRENT_BIT = 1;
constexpr GLbitfield GL_LINE_BIT = 4;
constexpr GLbitfield GL_POLYGON_BIT = 8;
constexpr GLbitfield GL_LIGHTING_BIT = 0x40;
constexpr GLbitfield GL_DEPTH_BUFFER_BIT = 0x100;
constexpr GLbitfield GL_VIEWPORT_BIT = 0x800;
constexpr GLbitfield GL_ENABLE_BIT = 0x2000;
constexpr GLbitfield GL_COLOR_BUFFER_BIT = 0x4000;
constexpr GLbitfield GL_TEXTURE_BIT = 0x40000;
constexpr GLbitfield GL_SCISSOR_BIT = 0x80000;
constexpr GLbitfield GL_ALL_ATTRIB_BITS = 0xffffffff;
constexpr GLenum GL_LINES = 1;
constexpr GLenum GL_LINE_LOOP = 2;
constexpr GLenum GL_LINE_STRIP = 3;
constexpr GLenum GL_TRIANGLES = 4;
constexpr GLenum GL_TRIANGLE_FAN = 6;
constexpr GLenum GL_QUADS = 7;
constexpr GLenum GL_QUAD_STRIP = 8;
constexpr GLenum GL_ZERO = 0;
constexpr GLenum GL_ONE = 1;
constexpr GLenum GL_SRC_COLOR = 0x300;
constexpr GLenum GL_SRC_ALPHA = 0x302;
constexpr GLenum GL_ONE_MINUS_SRC_ALPHA = 0x303;
constexpr GLenum GL_DST_ALPHA = 0x304;
constexpr GLenum GL_DST_COLOR = 0x306;
constexpr GLenum GL_LESS = 0x201;
constexpr GLenum GL_EQUAL = 0x202;
constexpr GLenum GL_LEQUAL = 0x203;
constexpr GLenum GL_GREATER = 0x204;
constexpr GLenum GL_ALWAYS = 0x207;
constexpr GLenum GL_FRONT = 0x404;
constexpr GLenum GL_BACK = 0x405;
constexpr GLenum GL_FRONT_AND_BACK = 0x408;
constexpr GLenum GL_LINE = 0x1b01;
constexpr GLenum GL_FILL = 0x1b02;
constexpr GLenum GL_CULL_FACE = 0xb44;
constexpr GLenum GL_LIGHTING = 0xb50;
constexpr GLenum GL_COLOR_MATERIAL = 0xb57;
constexpr GLenum GL_FOG = 0xb60;
constexpr GLenum GL_DEPTH_TEST = 0xb71;
constexpr GLenum GL_ALPHA_TEST = 0xbc0;
constexpr GLenum GL_BLEND = 0xbe2;
constexpr GLenum GL_SCISSOR_TEST = 0xc11;
constexpr GLenum GL_TEXTURE_GEN_S = 0xc60;
constexpr GLenum GL_TEXTURE_GEN_T = 0xc61;
constexpr GLenum GL_TEXTURE_2D = 0xde1;
constexpr GLenum GL_POLYGON_OFFSET_FILL = 0x8037;
constexpr GLenum GL_RESCALE_NORMAL = 0x803a;
constexpr GLenum GL_LIGHT0 = 0x4000;
constexpr GLenum GL_CURRENT_COLOR = 0xb00;
constexpr GLenum GL_VIEWPORT = 0xba2;
constexpr GLenum GL_MODELVIEW_MATRIX = 0xba6;
constexpr GLenum GL_PROJECTION_MATRIX = 0xba7;
constexpr GLenum GL_FOG_START = 0xb63;
constexpr GLenum GL_FOG_END = 0xb64;
constexpr GLenum GL_FOG_COLOR = 0xb66;
constexpr GLenum GL_AMBIENT = 0x1200;
constexpr GLenum GL_DIFFUSE = 0x1201;
constexpr GLenum GL_SPECULAR = 0x1202;
constexpr GLenum GL_POSITION = 0x1203;
constexpr GLenum GL_EMISSION = 0x1600;
constexpr GLenum GL_SHININESS = 0x1601;
constexpr GLenum GL_UNSIGNED_BYTE = 0x1401;
constexpr GLenum GL_FLOAT = 0x1406;
constexpr GLenum GL_MODELVIEW = 0x1700;
constexpr GLenum GL_PROJECTION = 0x1701;
constexpr GLenum GL_TEXTURE = 0x1702;
constexpr GLenum GL_RGB = 0x1907;
constexpr GLenum GL_RGBA = 0x1908;
constexpr GLenum GL_LUMINANCE = 0x1909;
constexpr GLenum GL_S = 0x2000;
constexpr GLenum GL_T = 0x2001;
constexpr GLenum GL_EYE_PLANE = 0x2502;
constexpr GLenum GL_NEAREST = 0x2600;
constexpr GLenum GL_LINEAR = 0x2601;
constexpr GLenum GL_NEAREST_MIPMAP_NEAREST = 0x2700;
constexpr GLenum GL_LINEAR_MIPMAP_NEAREST = 0x2701;
constexpr GLenum GL_LINEAR_MIPMAP_LINEAR = 0x2703;
constexpr GLenum GL_TEXTURE_MAG_FILTER = 0x2800;
constexpr GLenum GL_TEXTURE_MIN_FILTER = 0x2801;
constexpr GLenum GL_TEXTURE_WRAP_S = 0x2802;
constexpr GLenum GL_TEXTURE_WRAP_T = 0x2803;
constexpr GLenum GL_REPEAT = 0x2901;
constexpr GLenum GL_CLAMP = 0x2900;
constexpr GLenum GL_CLAMP_TO_EDGE = 0x812f;
constexpr GLenum GL_TEXTURE_MAX_LEVEL = 0x813d;
constexpr GLenum GL_TEXTURE_LOD_BIAS = 0x8501;
// Not in OpenGL. 1: the picture goes on past the edge of a surface, so MSAA needs no centroid there (ROBO-467)
constexpr GLenum GL_TEXTURE_SEAMLESS = 0x10000;
constexpr GLenum GL_VERTEX_ARRAY = 0x8074;
constexpr GLenum GL_NORMAL_ARRAY = 0x8075;
constexpr GLenum GL_COLOR_ARRAY = 0x8076;
constexpr GLenum GL_TEXTURE_COORD_ARRAY = 0x8078;
constexpr GLenum GL_TEXTURE0 = 0x84c0;
constexpr GLenum GL_TEXTURE1 = 0x84c1;

void glEnable(GLenum cap);
void glDisable(GLenum cap);
void glPushAttrib(GLbitfield mask);
void glPopAttrib();

void glColor3f(GLfloat r, GLfloat g, GLfloat b);
void glColor3fv(const GLfloat* rgb);
void glColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void glColor4fv(const GLfloat* rgba);
void glNormal3fv(const GLfloat* normal);
void glTexCoord2fv(const GLfloat* uv);

void glMatrixMode(GLenum mode);
void glPushMatrix();
void glPopMatrix();
void glLoadIdentity();
void glMultMatrixf(const GLfloat* m);
void glMultMatrixd(const GLdouble* m);
void glTranslatef(GLfloat x, GLfloat y, GLfloat z);
void glScalef(GLfloat x, GLfloat y, GLfloat z);
void glRotatef(GLfloat degrees, GLfloat x, GLfloat y, GLfloat z);
void glOrtho(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar);

void glGetFloatv(GLenum name, GLfloat* out);
void glGetDoublev(GLenum name, GLdouble* out);
void glGetIntegerv(GLenum name, GLint* out);

void glClear(GLbitfield mask);
void glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void glViewport(GLint x, GLint y, GLsizei width, GLsizei height);
void glScissor(GLint x, GLint y, GLsizei width, GLsizei height);

void glBlendFunc(GLenum source, GLenum destination);
void glAlphaFunc(GLenum func, GLfloat reference);
void glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a);
void glDepthFunc(GLenum func);
void glDepthMask(GLboolean write);
void glCullFace(GLenum face);
void glPolygonMode(GLenum face, GLenum mode);
void glPolygonOffset(GLfloat factor, GLfloat units);
void glLineWidth(GLfloat width); // polygons drawn as lines stay one pixel wide

void glFogf(GLenum name, GLfloat value); // linear fog
void glFogfv(GLenum name, const GLfloat* value);
void glLightfv(GLenum light, GLenum name, const GLfloat* value);
void glMaterialfv(GLenum face, GLenum name, const GLfloat* value);
void glMateriali(GLenum face, GLenum name, GLint value);

void glActiveTexture(GLenum unit); // unit 1 takes its coordinates from glTexGenfv
void glBindTexture(GLenum target, GLuint texture);
void glGenTextures(GLsizei count, GLuint* textures);
void glDeleteTextures(GLsizei count, const GLuint* textures);
void glTexParameteri(GLenum target, GLenum name, GLenum value);
void glTexParameterf(GLenum target, GLenum name, GLfloat value);
void glTexGenfv(GLenum coordinate, GLenum name, const GLfloat* plane);
// Rows without padding; makes all smaller levels as well. internalFormat is ignored: a texture is stored as RGBA.
void glTexImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void* pixels);

void glEnableClientState(GLenum array);
void glDisableClientState(GLenum array);
void glVertexPointer(GLint size, GLenum type, GLsizei stride, const void* data);
void glNormalPointer(GLenum type, GLsizei stride, const void* data);
void glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const void* data);
void glColorPointer(GLint size, GLenum type, GLsizei stride, const void* data);
void glDrawArrays(GLenum mode, GLint first, GLsizei count);

#endif
