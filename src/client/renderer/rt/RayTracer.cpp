#include "client/renderer/rt/RayTracer.h"

#ifndef __ANDROID__

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "SDL.h"

#include "client/Minecraft.h"
#include "client/renderer/rt/RtGL.h"
#include "client/renderer/rt/RtShaders.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"
#include "world/level/chunk/LevelChunk.h"
#include "world/level/dimension/Dimension.h"
#include "world/level/material/Material.h"
#include "world/level/material/LiquidMaterial.h"
#include "world/level/tile/Tile.h"
#include "world/phys/Vec3.h"

#include "OpenGL.h"

#ifndef GL_TEXTURE_3D
#define GL_TEXTURE_3D 0x806F
#endif
#ifndef GL_TEXTURE_WRAP_R
#define GL_TEXTURE_WRAP_R 0x8072
#endif

namespace
{
	constexpr unsigned F_OPAQUE = 1, F_WATER = 2, F_ALPHA = 4, F_EMISSIVE = 8, F_LAVA = 16, F_CUBE = 32, F_GRASS = 64, F_LEAF = 128;
	constexpr int UPLOADS_PER_FRAME = 6;
	constexpr int NOISE = 64;

	float clampf(float v, float lo, float hi)
	{
		return v < lo ? lo : (v > hi ? hi : v);
	}

	bool invert(const float m[16], float out[16])
	{
		float inv[16];
		inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
		inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
		inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
		inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
		inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
		inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
		inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
		inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
		inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
		inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
		inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
		inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
		inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
		inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
		inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
		inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
		float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
		if (std::fabs(det) < 1e-12f)
			return false;
		det = 1.0f / det;
		for (int i = 0; i < 16; i++)
			out[i] = inv[i] * det;
		return true;
	}

	void multiply(const float a[16], const float b[16], float out[16])
	{
		for (int c = 0; c < 4; c++)
			for (int r = 0; r < 4; r++)
				out[c * 4 + r] = a[0 * 4 + r] * b[c * 4 + 0] + a[1 * 4 + r] * b[c * 4 + 1] + a[2 * 4 + r] * b[c * 4 + 2] + a[3 * 4 + r] * b[c * 4 + 3];
	}

	GLuint compile(GLenum type, const char *src)
	{
		GLuint s = glCreateShader(type);
		glShaderSource(s, 1, &src, nullptr);
		glCompileShader(s);
		GLint ok = 0;
		glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
		if (!ok)
		{
			char log[4096];
			glGetShaderInfoLog(s, sizeof(log), nullptr, log);
			std::fprintf(stderr, "RayTracer: shader: %s\n", log);
			glDeleteShader(s);
			return 0;
		}
		return s;
	}

	// тайловый шум значений: решётка period^3, гладкая интерполяция
	float lattice(int x, int y, int z, int period, unsigned seed)
	{
		x = ((x % period) + period) % period;
		y = ((y % period) + period) % period;
		z = ((z % period) + period) % period;
		unsigned h = static_cast<unsigned>(x) * 73856093u ^ static_cast<unsigned>(y) * 19349663u ^ static_cast<unsigned>(z) * 83492791u ^ seed * 2654435761u;
		h ^= h >> 13;
		h *= 0x5bd1e995u;
		h ^= h >> 15;
		return static_cast<float>(h & 0xFFFFFF) / static_cast<float>(0xFFFFFF);
	}

	float valueNoise(float x, float y, float z, int period, unsigned seed)
	{
		int xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y)), zi = static_cast<int>(std::floor(z));
		float fx = x - xi, fy = y - yi, fz = z - zi;
		auto s = [](float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); };
		float u = s(fx), v = s(fy), w = s(fz);
		auto L = [&](int dx, int dy, int dz) { return lattice(xi + dx, yi + dy, zi + dz, period, seed); };
		float x00 = L(0, 0, 0) + (L(1, 0, 0) - L(0, 0, 0)) * u;
		float x10 = L(0, 1, 0) + (L(1, 1, 0) - L(0, 1, 0)) * u;
		float x01 = L(0, 0, 1) + (L(1, 0, 1) - L(0, 0, 1)) * u;
		float x11 = L(0, 1, 1) + (L(1, 1, 1) - L(0, 1, 1)) * u;
		float y0 = x00 + (x10 - x00) * v;
		float y1 = x01 + (x11 - x01) * v;
		return y0 + (y1 - y0) * w;
	}

	// клеточный шум (ворли), тайловый: кучевые «шапки» облаков
	float worley(float x, float y, float z, int period, unsigned seed)
	{
		int xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y)), zi = static_cast<int>(std::floor(z));
		float best = 9.0f;
		for (int dz = -1; dz <= 1; dz++)
			for (int dy = -1; dy <= 1; dy++)
				for (int dx = -1; dx <= 1; dx++)
				{
					int cx = xi + dx, cy = yi + dy, cz = zi + dz;
					float px = cx + lattice(cx, cy, cz, period, seed);
					float py = cy + lattice(cx, cy, cz, period, seed + 1);
					float pz = cz + lattice(cx, cy, cz, period, seed + 2);
					float ddx = px - x, ddy = py - y, ddz = pz - z;
					best = std::min(best, ddx * ddx + ddy * ddy + ddz * ddz);
				}
		return std::min(std::sqrt(best), 1.0f);
	}
}

namespace
{
	GLuint link(const char *vsSrc, const char *fsSrc)
	{
		GLuint vs = compile(GL_VERTEX_SHADER, vsSrc);
		GLuint fs = compile(GL_FRAGMENT_SHADER, fsSrc);
		if (!vs || !fs)
			return 0;
		GLuint p = glCreateProgram();
		glAttachShader(p, vs);
		glAttachShader(p, fs);
		glLinkProgram(p);
		glDeleteShader(vs);
		glDeleteShader(fs);
		GLint linked = 0;
		glGetProgramiv(p, GL_LINK_STATUS, &linked);
		if (!linked)
		{
			char log[4096];
			glGetProgramInfoLog(p, sizeof(log), nullptr, log);
			std::fprintf(stderr, "RayTracer: link: %s\n", log);
			glDeleteProgram(p);
			return 0;
		}
		return p;
	}

	void texture2D(GLuint tex, GLint internal, GLsizei w, GLsizei h, GLenum format, GLenum type, GLint filter)
	{
		glBindTexture(GL_TEXTURE_2D, tex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter == GL_LINEAR_MIPMAP_LINEAR ? GL_LINEAR : filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, format, type, nullptr);
	}
}

RayTracer &RayTracer::instance()
{
	static RayTracer rt;
	return rt;
}

bool RayTracer::active(Minecraft &mc)
{
	if (!mc.options.rayTracing || mc.options.anaglyph3d || mc.level == nullptr || mc.player == nullptr)
		return false;
	// верхний мир и Энд (у Энда своё небо и свет в шейдере); в Аду пока выключено
	if (mc.level->dimension->id != 0 && mc.level->dimension->id != 1)
		return false;
	if (!tried)
	{
		tried = true;
		ok = init();
		if (!ok)
			std::fprintf(stderr, "RayTracer: OpenGL 3.3 is not available, ray tracing stays off\n");
	}
	return ok;
}

bool RayTracer::init()
{
	if (!rtgl::load())
		return false;

	program = link(rtshaders::VERTEX, rtshaders::FRAGMENT);
	finalProgram = link(rtshaders::VERTEX, rtshaders::FINAL);
	terrainProgram = link(rtshaders::TERRAIN_VERTEX, rtshaders::TERRAIN_FRAGMENT);
	if (!program || !finalProgram || !terrainProgram)
		return false;

	rtgl::GenVertexArrays(1, &vao);
	rtgl::GenFramebuffers(1, &fbo);
	rtgl::GenFramebuffers(1, &opaqueFbo);
	rtgl::GenFramebuffers(1, &hdrFbo);

	glGenTextures(1, &voxTex);
	glBindTexture(GL_TEXTURE_3D, voxTex);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8UI, VOL_XZ, VOL_Y, VOL_XZ, 0, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, nullptr);
	{
		// пустой том: воздух с полным небесным светом
		std::vector<std::uint8_t> clear(static_cast<size_t>(VOL_XZ) * VOL_Y * 16 * 4, 0);
		for (size_t i = 2; i < clear.size(); i += 4)
			clear[i] = 0xF0;
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		for (int z = 0; z < VOL_XZ; z += 16)
			glTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, z, VOL_XZ, VOL_Y, 16, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, clear.data());
	}
	glBindTexture(GL_TEXTURE_3D, 0);

	buildLut();
	buildNoise();
	column.resize(16 * VOL_Y * 16 * 4);
	return glGetError() == GL_NO_ERROR || true;
}

void RayTracer::buildLut()
{
	// 16 бит: ячейки атласа до 511
	std::vector<std::uint16_t> data(256 * 16 * 4, 0);
	for (int id = 1; id < 256; id++)
	{
		Tile *t = Tile::tiles[id];
		if (t == nullptr)
			continue;
		int shape = t->getRenderShape();
		const Material *m = &t->material;
		for (int d = 0; d < 16; d++)
		{
			unsigned flags = 0;
			if (m == &Material::water)
				flags |= F_WATER;
			else if (m == &Material::lava)
				flags |= F_EMISSIVE | F_CUBE;
			else if (shape == Tile::SHAPE_BLOCK || shape == Tile::SHAPE_LOG)
			{
				if (t->isSolidRender())
					flags |= F_OPAQUE;
				else
					flags |= F_CUBE | F_ALPHA;
			}
			else if (shape == Tile::SHAPE_STAIRS || shape == Tile::SHAPE_CACTUS || shape == Tile::SHAPE_PISTON_BASE)
				flags |= F_CUBE;
			if ((flags & (F_OPAQUE | F_CUBE)) && Tile::lightEmission[id] > 0)
				flags |= F_EMISSIVE;
			if (id == 2)
				flags |= F_GRASS;
			if (id == 18)
				flags |= F_LEAF;
			if (id == 241)
				flags |= F_LAVA; // в шейдере это F_TINT: цветное стекло

			std::uint16_t *p = &data[(d * 256 + id) * 4];
			p[0] = static_cast<std::uint16_t>(t->getTexture(Facing::UP, d) & 0x1FF);
			p[1] = static_cast<std::uint16_t>(t->getTexture(Facing::NORTH, d) & 0x1FF);
			p[2] = static_cast<std::uint16_t>(t->getTexture(Facing::DOWN, d) & 0x1FF);
			p[3] = static_cast<std::uint16_t>(flags);
		}
	}
	glGenTextures(1, &lutTex);
	glBindTexture(GL_TEXTURE_2D, lutTex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16UI, 256, 16, 0, GL_RGBA_INTEGER, GL_UNSIGNED_SHORT, data.data());
	glBindTexture(GL_TEXTURE_2D, 0);
}

void RayTracer::buildNoise()
{
	std::vector<std::uint8_t> data(NOISE * NOISE * NOISE);
	for (int z = 0; z < NOISE; z++)
		for (int y = 0; y < NOISE; y++)
			for (int x = 0; x < NOISE; x++)
			{
				float fx = x / static_cast<float>(NOISE), fy = y / static_cast<float>(NOISE), fz = z / static_cast<float>(NOISE);
				float v = 0.0f, amp = 0.5f, norm = 0.0f;
				for (int o = 0; o < 4; o++)
				{
					int period = 4 << o;
					v += valueNoise(fx * period, fy * period, fz * period, period, 11u + o) * amp;
					norm += amp;
					amp *= 0.5f;
				}
				v /= norm;
				float w = 1.0f - worley(fx * 6.0f, fy * 6.0f, fz * 6.0f, 6, 77u);
				float w2 = 1.0f - worley(fx * 12.0f, fy * 12.0f, fz * 12.0f, 12, 91u);
				float cells = w * 0.7f + w2 * 0.3f;
				// перлин-ворли: шум значений, «надутый» клетками
				float n = v + (cells - 0.5f) * 0.55f;
				n = clampf((n - 0.15f) / 0.85f, 0.0f, 1.0f);
				data[(z * NOISE + y) * NOISE + x] = static_cast<std::uint8_t>(n * 255.0f);
			}
	glGenTextures(1, &noiseTex);
	glBindTexture(GL_TEXTURE_3D, noiseTex);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_REPEAT);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage3D(GL_TEXTURE_3D, 0, GL_R8, NOISE, NOISE, NOISE, 0, GL_RED, GL_UNSIGNED_BYTE, data.data());
	glBindTexture(GL_TEXTURE_3D, 0);
}

void RayTracer::resize(int w, int h)
{
	if (w == width && h == height && colorTex)
		return;
	width = w;
	height = h;
	if (!colorTex)
	{
		GLuint t[5];
		glGenTextures(5, t);
		colorTex = t[0];
		depthTex = t[1];
		opaqueColor = t[2];
		opaqueDepth = t[3];
		hdrTex = t[4];
	}
	texture2D(colorTex, GL_RGBA8, w, h, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
	texture2D(depthTex, GL_DEPTH_COMPONENT24, w, h, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
	texture2D(opaqueColor, GL_RGBA8, w, h, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
	texture2D(opaqueDepth, GL_DEPTH_COMPONENT24, w, h, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
	texture2D(hdrTex, GL_RGBA16F, w, h, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR_MIPMAP_LINEAR);
	rtgl::GenerateMipmap(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, 0);

	auto attach = [&](GLuint f, GLuint color, GLuint depth)
	{
		rtgl::BindFramebuffer(GL_FRAMEBUFFER, f);
		rtgl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
		rtgl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
		if (rtgl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		{
			std::fprintf(stderr, "RayTracer: framebuffer is incomplete, the shaders stay off\n");
			ok = false;
		}
	};
	attach(fbo, colorTex, depthTex);
	attach(opaqueFbo, opaqueColor, opaqueDepth);
	attach(hdrFbo, hdrTex, 0);
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RayTracer::beginTerrain()
{
	if (!sceneBound)
		return;
	glUseProgram(terrainProgram);
	GLint mode = 0;
	glGetIntegerv(GL_FOG_MODE, &mode);
	int fog = !glIsEnabled(GL_FOG) ? 0 : (mode == GL_LINEAR ? 1 : 2);
	float camPos[3] = { static_cast<float>(camBlock[0] & 1023) + camFrac[0], static_cast<float>(camBlock[1]) + camFrac[1], static_cast<float>(camBlock[2] & 1023) + camFrac[2] };
	glUniform1i(glGetUniformLocation(terrainProgram, "uTex"), 0);
	glUniform1i(glGetUniformLocation(terrainProgram, "uFogMode"), fog);
	glUniformMatrix4fv(glGetUniformLocation(terrainProgram, "uInvView"), 1, GL_FALSE, invView);
	glUniform3fv(glGetUniformLocation(terrainProgram, "uCamPos"), 1, camPos);
	glUniform1f(glGetUniformLocation(terrainProgram, "uTime"), static_cast<float>(SDL_GetTicks() % 3600000u) * 0.001f);
}

void RayTracer::endTerrain()
{
	if (sceneBound)
		glUseProgram(0);
}

void RayTracer::captureOpaque()
{
	if (!sceneBound)
		return;
	rtgl::BindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
	rtgl::BindFramebuffer(GL_DRAW_FRAMEBUFFER, opaqueFbo);
	rtgl::BlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
}

void RayTracer::beginScene(int w, int h)
{
	resize(w, h);
	if (!ok)
		return;
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
	sceneBound = true;
}

void RayTracer::captureCamera(double x, double y, double z)
{
	float proj[16], view[16];
	glGetFloatv(GL_PROJECTION_MATRIX, proj);
	glGetFloatv(GL_MODELVIEW_MATRIX, view);
	invert(proj, invProj);
	invert(view, invView);
	multiply(proj, view, viewProj);
	double fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
	camBlock[0] = static_cast<int>(fx);
	camBlock[1] = static_cast<int>(fy);
	camBlock[2] = static_cast<int>(fz);
	camFrac[0] = static_cast<float>(x - fx);
	camFrac[1] = static_cast<float>(y - fy);
	camFrac[2] = static_cast<float>(z - fz);
}

void RayTracer::markDirty(int x0, int z0, int x1, int z1)
{
	for (int cz = z0 >> 4; cz <= (z1 >> 4); cz++)
		for (int cx = x0 >> 4; cx <= (x1 >> 4); cx++)
		{
			Slot &s = slots[(cz & (SLOTS - 1)) * SLOTS + (cx & (SLOTS - 1))];
			if (s.cx == cx && s.cz == cz)
				s.dirty = true;
		}
}

void RayTracer::uploadColumn(Level &level, int cx, int cz)
{
	Slot &s = slots[(cz & (SLOTS - 1)) * SLOTS + (cx & (SLOTS - 1))];
	bool loaded = level.hasChunkAt(cx * 16, 64, cz * 16);
	std::shared_ptr<LevelChunk> chunk = loaded ? level.getChunk(cx, cz) : nullptr;
	if (chunk)
	{
		for (int z = 0; z < 16; z++)
			for (int y = 0; y < VOL_Y; y++)
				for (int x = 0; x < 16; x++)
				{
					std::uint8_t *p = &column[((z * VOL_Y + y) * 16 + x) * 4];
					p[0] = chunk->blocks[(x << 11) | (z << 7) | y];
					p[1] = static_cast<std::uint8_t>(chunk->data.get(x, y, z));
					p[2] = static_cast<std::uint8_t>((chunk->skyLight.get(x, y, z) << 4) | chunk->blockLight.get(x, y, z));
					p[3] = 0;
				}
	}
	else
	{
		for (size_t i = 0; i < column.size(); i += 4)
		{
			column[i] = column[i + 1] = column[i + 3] = 0;
			column[i + 2] = 0xF0;
		}
	}
	glBindTexture(GL_TEXTURE_3D, voxTex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage3D(GL_TEXTURE_3D, 0, (cx & (SLOTS - 1)) * 16, 0, (cz & (SLOTS - 1)) * 16, 16, VOL_Y, 16, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, column.data());
	glBindTexture(GL_TEXTURE_3D, 0);
	s.cx = cx;
	s.cz = cz;
	s.filled = chunk != nullptr;
	s.dirty = false;
}

void RayTracer::updateVolume(Level &level, int camX, int camZ)
{
	if (volumeLevel != &level)
	{
		volumeLevel = &level;
		for (Slot &s : slots)
		{
			s = Slot();
			s.cx = 0x7FFFFFF;
		}
	}
	int pcx = camX >> 4, pcz = camZ >> 4;
	// ближние чанки первыми
	static std::vector<std::pair<int, int>> order;
	if (order.empty())
	{
		for (int dz = -8; dz < 8; dz++)
			for (int dx = -8; dx < 8; dx++)
				order.emplace_back(dx, dz);
		std::sort(order.begin(), order.end(), [](const std::pair<int, int> &a, const std::pair<int, int> &b) { return a.first * a.first + a.second * a.second < b.first * b.first + b.second * b.second; });
	}
	int budget = UPLOADS_PER_FRAME;
	for (const auto &o : order)
	{
		int cx = pcx + o.first, cz = pcz + o.second;
		Slot &s = slots[(cz & (SLOTS - 1)) * SLOTS + (cx & (SLOTS - 1))];
		bool other = s.cx != cx || s.cz != cz;
		bool want = other || s.dirty || (!s.filled && level.hasChunkAt(cx * 16, 64, cz * 16));
		if (!want)
			continue;
		uploadColumn(level, cx, cz);
		if (--budget <= 0)
			break;
	}
}

void RayTracer::composite(Minecraft &mc, float a)
{
	if (!sceneBound)
		return;
	sceneBound = false;
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, 0);

	Level &level = *mc.level;
	updateVolume(level, camBlock[0], camBlock[2]);

	float th = level.getTimeOfDay(a) * 6.2831853f;
	// как в renderSky: поворот -90 по Y, затем угол по X - восход на востоке (+x), закат на западе
	float sun[3] = { -std::sin(th), std::cos(th), 0.0f };
	float rain = level.getRainStrength(a);
	Vec3 *sky = level.getSkyColor(*mc.player, a);
	float skyColor[3] = { static_cast<float>(sky->x), static_cast<float>(sky->y), static_cast<float>(sky->z) };
	bool underwater = mc.player->isUnderLiquid(Material::water);
	float time = static_cast<float>(SDL_GetTicks() % 3600000u) * 0.001f;

	glViewport(0, 0, width, height);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(false);
	glDisable(GL_BLEND);
	glDisable(GL_CULL_FACE);
	glDisable(GL_FOG);
	glDisable(GL_ALPHA_TEST);
	rtgl::BindVertexArray(vao);

	// 1: кадр в HDR
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, hdrFbo);
	glUseProgram(program);
	auto loc = [&](const char *n) { return glGetUniformLocation(program, n); };
	const GLuint tex2d[] = { colorTex, depthTex, opaqueColor, opaqueDepth };
	const char *names2d[] = { "uScene", "uDepth", "uOpaque", "uOpaqueDepth" };
	for (int i = 0; i < 4; i++)
	{
		glActiveTexture(GL_TEXTURE0 + 1 + i);
		glBindTexture(GL_TEXTURE_2D, tex2d[i]);
		glUniform1i(loc(names2d[i]), 1 + i);
	}
	glActiveTexture(GL_TEXTURE0 + 5);
	glBindTexture(GL_TEXTURE_3D, voxTex);
	glUniform1i(loc("uVox"), 5);
	glActiveTexture(GL_TEXTURE0 + 6);
	glBindTexture(GL_TEXTURE_2D, lutTex);
	glUniform1i(loc("uLut"), 6);
	glActiveTexture(GL_TEXTURE0 + 7);
	glBindTexture(GL_TEXTURE_2D, mc.textures.loadTexture(u"/terrain.png"));
	glUniform1i(loc("uAtlas"), 7);
	glActiveTexture(GL_TEXTURE0 + 8);
	glBindTexture(GL_TEXTURE_3D, noiseTex);
	glUniform1i(loc("uNoise"), 8);
	glUniformMatrix4fv(loc("uInvProj"), 1, GL_FALSE, invProj);
	glUniformMatrix4fv(loc("uInvView"), 1, GL_FALSE, invView);
	glUniformMatrix4fv(loc("uViewProj"), 1, GL_FALSE, viewProj);
	glUniform3i(loc("uCamBlock"), camBlock[0], camBlock[1], camBlock[2]);
	glUniform3fv(loc("uCamFrac"), 1, camFrac);
	glUniform3fv(loc("uSunDir"), 1, sun);
	glUniform3fv(loc("uSkyColor"), 1, skyColor);
	{
		// туман, которым игра покрыла мир (setupFog(0) в renderLevel)
		float fogColor[4] = {}, fogStart = 0.0f, fogEnd = 0.0f, fogDensity = 0.0f;
		GLint fogMode = 0;
		glGetFloatv(GL_FOG_COLOR, fogColor);
		glGetFloatv(GL_FOG_START, &fogStart);
		glGetFloatv(GL_FOG_END, &fogEnd);
		glGetIntegerv(GL_FOG_MODE, &fogMode);
		glGetFloatv(GL_FOG_DENSITY, &fogDensity);
		glUniform1f(loc("uFogDensity"), fogMode == GL_EXP ? fogDensity : 0.0f);
		if (fogMode != GL_LINEAR)
			fogStart = fogEnd = 0.0f;
		glUniform3fv(loc("uFogColor"), 1, fogColor);
		glUniform2f(loc("uFogRange"), fogStart, fogEnd);
	}
	glUniform1f(loc("uRain"), rain);
	glUniform1f(loc("uTime"), time);
	glUniform1i(loc("uUnderwater"), underwater ? 1 : 0);
	glUniform2f(loc("uTexel"), 1.0f / width, 1.0f / height);
	glUniform1i(loc("uFrame"), frame++);
	glUniform1i(loc("uDimension"), level.dimension->id);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// 2: свечение из мип-уровней, тональная кривая, в экран
	glActiveTexture(GL_TEXTURE0 + 1);
	glBindTexture(GL_TEXTURE_2D, hdrTex);
	rtgl::GenerateMipmap(GL_TEXTURE_2D);
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, 0);
	glUseProgram(finalProgram);
	glUniform1i(glGetUniformLocation(finalProgram, "uHdr"), 1);
	glUniform1f(glGetUniformLocation(finalProgram, "uExposure"), 1.2f);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	rtgl::BindVertexArray(0);
	glUseProgram(0);
	for (int unit = 8; unit >= 1; unit--)
	{
		glActiveTexture(GL_TEXTURE0 + unit);
		glBindTexture(GL_TEXTURE_2D, 0);
		glBindTexture(GL_TEXTURE_3D, 0);
	}
	glActiveTexture(GL_TEXTURE0);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(true);
	glEnable(GL_CULL_FACE);
	glEnable(GL_ALPHA_TEST);
}

#else

RayTracer &RayTracer::instance()
{
	static RayTracer rt;
	return rt;
}
bool RayTracer::active(Minecraft &) { return false; }
void RayTracer::beginScene(int, int) {}
void RayTracer::captureCamera(double, double, double) {}
void RayTracer::composite(Minecraft &, float) {}
void RayTracer::captureOpaque() {}
void RayTracer::beginTerrain() {}
void RayTracer::endTerrain() {}
void RayTracer::markDirty(int, int, int, int) {}

#endif
