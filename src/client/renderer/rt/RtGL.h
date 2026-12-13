#pragma once

// функции OpenGL 3.x, которых нет в glad (он собран под 2.1): кадровые буферы и blit.
// грузятся через SDL после создания контекста.

#ifndef __ANDROID__

#include "OpenGL.h"

#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#endif
#ifndef GL_RGBA16UI
#define GL_RGBA16UI 0x8D76
#endif
#ifndef GL_RGBA8UI
#define GL_RGBA8UI 0x8D7C
#endif
#ifndef GL_RGBA_INTEGER
#define GL_RGBA_INTEGER 0x8D99
#endif
#ifndef GL_DEPTH_COMPONENT24
#define GL_DEPTH_COMPONENT24 0x81A6
#endif
#ifndef GL_R8
#define GL_R8 0x8229
#endif
#ifndef GL_RGBA16F
#define GL_RGBA16F 0x881A
#endif
#ifndef GL_HALF_FLOAT
#define GL_HALF_FLOAT 0x140B
#endif
#ifndef GL_COLOR_ATTACHMENT1
#define GL_COLOR_ATTACHMENT1 0x8CE1
#endif
#ifndef GL_COLOR
#define GL_COLOR 0x1800
#endif
#ifndef GL_RED
#define GL_RED 0x1903
#endif

namespace rtgl
{
	using PFNGENFRAMEBUFFERS = void(APIENTRY *)(GLsizei, GLuint *);
	using PFNDELETEFRAMEBUFFERS = void(APIENTRY *)(GLsizei, const GLuint *);
	using PFNBINDFRAMEBUFFER = void(APIENTRY *)(GLenum, GLuint);
	using PFNFRAMEBUFFERTEXTURE2D = void(APIENTRY *)(GLenum, GLenum, GLenum, GLuint, GLint);
	using PFNCHECKFRAMEBUFFERSTATUS = GLenum(APIENTRY *)(GLenum);
	using PFNBLITFRAMEBUFFER = void(APIENTRY *)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
	using PFNGENVERTEXARRAYS = void(APIENTRY *)(GLsizei, GLuint *);
	using PFNBINDVERTEXARRAY = void(APIENTRY *)(GLuint);

	extern PFNGENFRAMEBUFFERS GenFramebuffers;
	extern PFNDELETEFRAMEBUFFERS DeleteFramebuffers;
	extern PFNBINDFRAMEBUFFER BindFramebuffer;
	extern PFNFRAMEBUFFERTEXTURE2D FramebufferTexture2D;
	extern PFNCHECKFRAMEBUFFERSTATUS CheckFramebufferStatus;
	extern PFNBLITFRAMEBUFFER BlitFramebuffer;
	extern PFNGENVERTEXARRAYS GenVertexArrays;
	extern PFNBINDVERTEXARRAY BindVertexArray;
	using PFNGENERATEMIPMAP = void(APIENTRY *)(GLenum);
	extern PFNGENERATEMIPMAP GenerateMipmap;
	using PFNDRAWBUFFERS = void(APIENTRY *)(GLsizei, const GLenum *);
	using PFNCLEARBUFFERFV = void(APIENTRY *)(GLenum, GLint, const GLfloat *);
	extern PFNDRAWBUFFERS DrawBuffers;
	extern PFNCLEARBUFFERFV ClearBufferfv;

	/// грузит функции и проверяет версию контекста.
	/// @return true, если всё есть и контекст не ниже 3.3
	bool load();
}

#endif
