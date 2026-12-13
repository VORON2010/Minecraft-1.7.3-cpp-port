#ifndef __ANDROID__

#include "client/renderer/rt/RtGL.h"

#include <cstdio>

#include "SDL.h"

namespace rtgl
{
	PFNGENFRAMEBUFFERS GenFramebuffers = nullptr;
	PFNDELETEFRAMEBUFFERS DeleteFramebuffers = nullptr;
	PFNBINDFRAMEBUFFER BindFramebuffer = nullptr;
	PFNFRAMEBUFFERTEXTURE2D FramebufferTexture2D = nullptr;
	PFNCHECKFRAMEBUFFERSTATUS CheckFramebufferStatus = nullptr;
	PFNBLITFRAMEBUFFER BlitFramebuffer = nullptr;
	PFNGENVERTEXARRAYS GenVertexArrays = nullptr;
	PFNBINDVERTEXARRAY BindVertexArray = nullptr;
	PFNGENERATEMIPMAP GenerateMipmap = nullptr;
	PFNDRAWBUFFERS DrawBuffers = nullptr;
	PFNCLEARBUFFERFV ClearBufferfv = nullptr;

	template <class T>
	static bool get(T &out, const char *name)
	{
		out = reinterpret_cast<T>(SDL_GL_GetProcAddress(name));
		return out != nullptr;
	}

	bool load()
	{
		const char *version = reinterpret_cast<const char *>(glGetString(GL_VERSION));
		int major = 0, minor = 0;
		if (version == nullptr || sscanf_s(version, "%d.%d", &major, &minor) != 2)
			return false;
		if (major < 3 || (major == 3 && minor < 3))
			return false;

		bool ok = true;
		ok &= get(GenFramebuffers, "glGenFramebuffers");
		ok &= get(DeleteFramebuffers, "glDeleteFramebuffers");
		ok &= get(BindFramebuffer, "glBindFramebuffer");
		ok &= get(FramebufferTexture2D, "glFramebufferTexture2D");
		ok &= get(CheckFramebufferStatus, "glCheckFramebufferStatus");
		ok &= get(BlitFramebuffer, "glBlitFramebuffer");
		ok &= get(GenVertexArrays, "glGenVertexArrays");
		ok &= get(BindVertexArray, "glBindVertexArray");
		ok &= get(GenerateMipmap, "glGenerateMipmap");
		ok &= get(DrawBuffers, "glDrawBuffers");
		ok &= get(ClearBufferfv, "glClearBufferfv");
		return ok;
	}
}

#endif
