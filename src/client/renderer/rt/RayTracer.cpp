#include "client/renderer/rt/RayTracer.h"

#ifndef __ANDROID__

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "SDL.h"

#include "client/Minecraft.h"
#include "client/renderer/rt/RtGL.h"
#include "client/renderer/rt/RtShaders.h"
#include "client/renderer/entity/EntityRenderDispatcher.h"
#include "world/entity/Mob.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"
#include "world/level/LightLayer.h"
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

// проход карты теней: рендеры сущностей не рисуют в нём пятна-тени, огонь и ники.
// пятно-тень игры не нужно и в обычном кадре с трассировкой: там есть настоящая
bool g_rtShadowPass = false;
bool g_rtNoBlob = false;

namespace
{
// где недавно поменялся свет блоков: шейдер непрямого света там забывает историю
struct LightKick
{
	int x, y, z;
	Uint32 t;
};
LightKick g_kicks[8];
int g_kickN = 0;
const Uint32 KICK_MS = 900;
// свет каждой клетки тома, каким его залили в прошлый раз (сравнить с новым)
std::vector<std::uint8_t> g_lightCache;

void addKick(int x, int y, int z)
{
	Uint32 now = SDL_GetTicks();
	int oldest = 0;
	for (int i = 0; i < g_kickN; i++)
	{
		LightKick &k = g_kicks[i];
		if (std::abs(k.x - x) + std::abs(k.y - y) + std::abs(k.z - z) < 8)
		{
			k.x = (k.x + x) / 2;
			k.y = (k.y + y) / 2;
			k.z = (k.z + z) / 2;
			k.t = now;
			return;
		}
		if (k.t < g_kicks[oldest].t)
			oldest = i;
	}
	if (g_kickN < 8)
		g_kicks[g_kickN++] = { x, y, z, now };
	else
		g_kicks[oldest] = { x, y, z, now };
}
}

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
	GLuint compileParts(GLenum type, const char *a, const char *b)
	{
		GLuint s = glCreateShader(type);
		const char *src[2] = { a, b };
		glShaderSource(s, 2, src, nullptr);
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

	// для отладки: B173_RT_DIR=<папка> берёт шейдеры из файлов (common/main/gi/adapt/final/terrain_vs/terrain_fs.glsl),
	// чтобы менять их без пересборки
	const char *shaderSrc(const char *name, const char *builtin)
	{
		static std::string store[16];
		static int used = 0;
		const char *dir = std::getenv("B173_RT_DIR");
		if (dir == nullptr || used >= 16)
			return builtin;
		std::ifstream f(std::string(dir) + "/" + name + ".glsl", std::ios::binary);
		if (!f)
			return builtin;
		std::stringstream ss;
		ss << f.rdbuf();
		store[used] = ss.str();
		std::fprintf(stderr, "RayTracer: %s.glsl from %s\n", name, dir);
		return store[used++].c_str();
	}

	GLuint link(const char *vsSrc, const char *fsSrc, const char *fsSrc2 = nullptr)
	{
		GLuint vs = compile(GL_VERTEX_SHADER, vsSrc);
		GLuint fs = fsSrc2 ? compileParts(GL_FRAGMENT_SHADER, fsSrc, fsSrc2) : compile(GL_FRAGMENT_SHADER, fsSrc);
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

	const char *common = shaderSrc("common", rtshaders::COMMON);
	program = link(rtshaders::VERTEX, common, shaderSrc("main", rtshaders::MAIN));
	giProgram = link(rtshaders::VERTEX, common, shaderSrc("gi", rtshaders::GI_MAIN));
	adaptProgram = link(rtshaders::VERTEX, shaderSrc("adapt", rtshaders::ADAPT));
	skyProgram = link(rtshaders::VERTEX, common, shaderSrc("sky", rtshaders::SKY_MAIN));
	transProgram = link(rtshaders::VERTEX, common, shaderSrc("trans", rtshaders::TRANS_MAIN));
	msProgram = link(rtshaders::VERTEX, common, shaderSrc("ms", rtshaders::MS_MAIN));
	finalProgram = link(rtshaders::VERTEX, shaderSrc("final", rtshaders::FINAL));
	terrainProgram = link(shaderSrc("terrain_vs", rtshaders::TERRAIN_VERTEX), shaderSrc("terrain_fs", rtshaders::TERRAIN_FRAGMENT));
	atrousProgram = link(rtshaders::VERTEX, common, shaderSrc("atrous", rtshaders::ATROUS_MAIN));
	taaProgram = link(rtshaders::VERTEX, common, shaderSrc("taa", rtshaders::TAA_MAIN));
	rainProgram = link(shaderSrc("rain_vs", rtshaders::RAIN_VERTEX), shaderSrc("rain_fs", rtshaders::RAIN_FRAGMENT));
	if (!program || !finalProgram || !terrainProgram || !giProgram || !adaptProgram || !skyProgram || !rainProgram || !transProgram || !msProgram || !atrousProgram || !taaProgram)
		return false;

	rtgl::GenVertexArrays(1, &vao);
	rtgl::GenFramebuffers(1, &fbo);
	rtgl::GenFramebuffers(1, &opaqueFbo);
	rtgl::GenFramebuffers(1, &hdrFbo);
	rtgl::GenFramebuffers(2, giFbo);
	rtgl::GenFramebuffers(2, expFbo);
	glGenTextures(2, expTex);
	for (int i = 0; i < 2; i++)
	{
		texture2D(expTex[i], GL_RGBA16F, 1, 1, GL_RGBA, GL_HALF_FLOAT, GL_NEAREST);
		const GLfloat zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1, 1, GL_RGBA, GL_FLOAT, zero);
		rtgl::BindFramebuffer(GL_FRAMEBUFFER, expFbo[i]);
		rtgl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, expTex[i], 0);
	}
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, 0);
	glBindTexture(GL_TEXTURE_2D, 0);

	auto lutTarget = [](unsigned int &tex, unsigned int &fb, int w, int h)
	{
		glGenTextures(1, &tex);
		texture2D(tex, GL_RGBA16F, w, h, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR);
		rtgl::GenFramebuffers(1, &fb);
		rtgl::BindFramebuffer(GL_FRAMEBUFFER, fb);
		rtgl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
	};
	lutTarget(skyTex, skyFbo, SKY_W, SKY_H);
	lutTarget(transTex, transFbo, 256, 64);
	lutTarget(msTex, msFbo, 32, 32);
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, 0);
	glBindTexture(GL_TEXTURE_2D, 0);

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
		GLuint t[14];
		glGenTextures(14, t);
		atrousTex[0] = t[10];
		atrousTex[1] = t[11];
		taaTex[0] = t[12];
		taaTex[1] = t[13];
		colorTex = t[0];
		depthTex = t[1];
		opaqueColor = t[2];
		opaqueDepth = t[3];
		hdrTex = t[4];
		albedoTex = t[5];
		giTex[0] = t[6];
		giTex[1] = t[7];
		geomTex[0] = t[8];
		geomTex[1] = t[9];
	}
	giW = (w + 1) / 2;
	giH = (h + 1) / 2;
	histValid = false;
	taaValid = false;
	for (int i = 0; i < 2; i++)
	{
		texture2D(atrousTex[i], GL_RGBA16F, (w + 1) / 2, (h + 1) / 2, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR);
		texture2D(taaTex[i], GL_RGBA16F, w, h, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR_MIPMAP_LINEAR);
		rtgl::GenerateMipmap(GL_TEXTURE_2D);
	}
	texture2D(colorTex, GL_RGBA8, w, h, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
	texture2D(depthTex, GL_DEPTH_COMPONENT24, w, h, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
	texture2D(opaqueColor, GL_RGBA8, w, h, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
	texture2D(opaqueDepth, GL_DEPTH_COMPONENT24, w, h, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
	texture2D(albedoTex, GL_RGBA16F, w, h, GL_RGBA, GL_HALF_FLOAT, GL_NEAREST);
	for (int i = 0; i < 2; i++)
	{
		texture2D(giTex[i], GL_RGBA16F, giW, giH, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR);
		texture2D(geomTex[i], GL_RGBA16F, giW, giH, GL_RGBA, GL_HALF_FLOAT, GL_NEAREST);
	}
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
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, fbo);
	rtgl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, albedoTex, 0);
	for (int i = 0; i < 2; i++)
	{
		rtgl::BindFramebuffer(GL_FRAMEBUFFER, giFbo[i]);
		rtgl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, giTex[i], 0);
		rtgl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, geomTex[i], 0);
		const GLenum both[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
		rtgl::DrawBuffers(2, both);
		if (rtgl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		{
			std::fprintf(stderr, "RayTracer: GI framebuffer is incomplete, the shaders stay off\n");
			ok = false;
		}
	}
	for (int i = 0; i < 2; i++)
	{
		if (!atrousFbo[i])
			rtgl::GenFramebuffers(1, &atrousFbo[i]);
		if (!taaFbo[i])
			rtgl::GenFramebuffers(1, &taaFbo[i]);
		attach(atrousFbo[i], atrousTex[i], 0);
		attach(taaFbo[i], taaTex[i], 0);
	}
	attach(opaqueFbo, opaqueColor, opaqueDepth);
	attach(hdrFbo, hdrTex, 0);
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RayTracer::beginTerrain()
{
	if (!sceneBound)
		return;
	glUseProgram(terrainProgram);
	const GLenum both[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
	rtgl::DrawBuffers(2, both);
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
	if (!sceneBound)
		return;
	glUseProgram(0);
	const GLenum one = GL_COLOR_ATTACHMENT0;
	rtgl::DrawBuffers(1, &one);
}

void RayTracer::projectionJitter(int w, int h, float &jx, float &jy) const
{
	// Холтон 2,3 по 16 кадрам, в пределах пикселя
	auto halton = [](int i, int b)
	{
		float f = 1.0f, r = 0.0f;
		for (; i > 0; i /= b)
		{
			f /= static_cast<float>(b);
			r += f * static_cast<float>(i % b);
		}
		return r;
	};
	int k = (frame % 16) + 1;
	jx = (halton(k, 2) - 0.5f) * 2.0f / static_cast<float>(std::max(w, 1));
	jy = (halton(k, 3) - 0.5f) * 2.0f / static_cast<float>(std::max(h, 1));
}

void RayTracer::beginRain()
{
	if (!ok)
		return;
	glUseProgram(rainProgram);
	glActiveTexture(GL_TEXTURE0 + 1);
	glBindTexture(GL_TEXTURE_2D, depthTex);
	glActiveTexture(GL_TEXTURE0);
	glUniform1i(glGetUniformLocation(rainProgram, "uTex"), 0);
	glUniform1i(glGetUniformLocation(rainProgram, "uDepth"), 1);
	glUniform2f(glGetUniformLocation(rainProgram, "uTexel"), 1.0f / width, 1.0f / height);
	// в экранном буфере глубины сцены нет: проверка в шейдере
	glDepthFunc(GL_ALWAYS);
	glDepthMask(false);
}

void RayTracer::endRain()
{
	if (!ok)
		return;
	glUseProgram(0);
	glActiveTexture(GL_TEXTURE0 + 1);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE0);
	glDepthFunc(GL_LEQUAL);
	glDepthMask(true);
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
	{
		// цвет поверхности: 0 там, где шейдер чанков ничего не нарисовал
		const GLenum both[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
		rtgl::DrawBuffers(2, both);
		const GLfloat zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		rtgl::ClearBufferfv(GL_COLOR, 1, zero);
		const GLenum one = GL_COLOR_ATTACHMENT0;
		rtgl::DrawBuffers(1, &one);
	}
	sceneBound = true;
	g_rtNoBlob = true;
}

void RayTracer::captureCamera(double x, double y, double z)
{
	float proj[16], view[16];
	glGetFloatv(GL_PROJECTION_MATRIX, proj);
	glGetFloatv(GL_MODELVIEW_MATRIX, view);
	invert(proj, invProj);
	invert(view, invView);
	multiply(proj, view, viewProj);
	projectionJitter(width > 0 ? width : 1, height > 0 ? height : 1, jitterNdc[0], jitterNdc[1]);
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
	int si = (cz & (SLOTS - 1)) * SLOTS + (cx & (SLOTS - 1));
	Slot &s = slots[si];
	bool loaded = level.hasChunkAt(cx * 16, 64, cz * 16);
	const size_t colCells = 16 * VOL_Y * 16;
	if (g_lightCache.size() != colCells * SLOTS * SLOTS)
		g_lightCache.assign(colCells * SLOTS * SLOTS, 0);
	std::uint8_t *cache = &g_lightCache[si * colCells];
	// тот же чанк заливается заново: сравниваем свет, чтобы знать, где он поменялся
	bool same = s.cx == cx && s.cz == cz && s.filled;
	long long sx = 0, sy = 0, sz = 0, changed = 0;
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
					size_t ci = (z * VOL_Y + y) * 16 + x;
					if (same && cache[ci] != p[2])
					{
						sx += x;
						sy += y;
						sz += z;
						changed++;
					}
					cache[ci] = p[2];
				}
		if (changed > 0)
			addKick(cx * 16 + static_cast<int>(sx / changed), static_cast<int>(sy / changed), cz * 16 + static_cast<int>(sz / changed));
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
	g_rtNoBlob = false;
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
	// мокрость: под дождём намокает за ~15 с, после него сохнет ~2.5 минуты
	static float wetness = 0.0f;
	static Uint32 wetTick = 0;
	{
		Uint32 now = SDL_GetTicks();
		float dt = wetTick == 0 ? 0.0f : std::min(static_cast<float>(now - wetTick) * 0.001f, 0.5f);
		wetTick = now;
		if (rain > wetness)
			wetness = std::min(rain, wetness + dt / 15.0f);
		else
			wetness = std::max(rain, wetness - dt / 150.0f);
		// B173_WET=0..1 - для снимков: мокро без дождя
		if (const char *w = std::getenv("B173_WET"))
			wetness = static_cast<float>(std::atof(w));
		if (level.dimension->id != 0)
			wetness = 0.0f;
	}
	const float wet = wetness;

	// карта теней сущностей: модели игрока и мобов рисуются по-настоящему (с руками, ногами
	// и анимацией) в глубину со стороны солнца, квадрат 2*SH_R блоков вокруг камеры
	static GLuint shadowFbo = 0, shadowTex = 0;
	static float shadowMat[16] = {};
	const int SH_SIZE = 2048;
	const float SH_R = 40.0f, SH_D = 160.0f;
	int shadowOn = 0;
	if (level.dimension->id == 0 && std::getenv("B173_NOENTSHADOW") == nullptr)
	{
		if (!shadowFbo)
		{
			glGenTextures(1, &shadowTex);
			texture2D(shadowTex, GL_DEPTH_COMPONENT24, SH_SIZE, SH_SIZE, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, 0x884C /* COMPARE_MODE */, 0x884E /* COMPARE_REF_TO_TEXTURE */);
			glTexParameteri(GL_TEXTURE_2D, 0x884D /* COMPARE_FUNC */, GL_LEQUAL);
			glBindTexture(GL_TEXTURE_2D, 0);
			rtgl::GenFramebuffers(1, &shadowFbo);
			rtgl::BindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
			rtgl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex, 0);
			glDrawBuffer(GL_NONE);
			glReadBuffer(GL_NONE);
			if (rtgl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
			{
				std::fprintf(stderr, "RayTracer: shadow framebuffer is incomplete\n");
				shadowTex = 0;
			}
			rtgl::BindFramebuffer(GL_FRAMEBUFFER, 0);
		}
		// свет как в шейдере: солнце днём, луна ночью
		float L[3] = { sun[0], sun[1], sun[2] };
		if (sun[1] < -0.02f)
			for (float &v : L)
				v = -v;
		if (shadowTex && L[1] > 0.03f)
		{
			// базис: z к свету, x и y поперёк. солнце ходит в плоскости xy, ось z мира всегда поперёк
			float X[3] = { L[1], -L[0], 0.0f };
			float xl = std::sqrt(X[0] * X[0] + X[1] * X[1]);
			X[0] /= xl; X[1] /= xl;
			float Y[3] = { L[1] * X[2] - L[2] * X[1], L[2] * X[0] - L[0] * X[2], L[0] * X[1] - L[1] * X[0] };
			// центр карты привязан к текселям мира: края теней не ползают при ходьбе
			double cw[3] = { camBlock[0] + static_cast<double>(camFrac[0]), camBlock[1] + static_cast<double>(camFrac[1]), camBlock[2] + static_cast<double>(camFrac[2]) };
			double texel = 2.0 * SH_R / SH_SIZE;
			double lx = cw[0] * X[0] + cw[1] * X[1] + cw[2] * X[2];
			double ly = cw[0] * Y[0] + cw[1] * Y[1] + cw[2] * Y[2];
			float ox = static_cast<float>(lx - std::floor(lx / texel) * texel);
			float oy = static_cast<float>(ly - std::floor(ly / texel) * texel);
			float view[16] = {
				X[0], Y[0], L[0], 0.0f,
				X[1], Y[1], L[1], 0.0f,
				X[2], Y[2], L[2], 0.0f,
				ox, oy, 0.0f, 1.0f };
			float proj[16] = {
				1.0f / SH_R, 0.0f, 0.0f, 0.0f,
				0.0f, 1.0f / SH_R, 0.0f, 0.0f,
				0.0f, 0.0f, -1.0f / SH_D, 0.0f,
				0.0f, 0.0f, 0.0f, 1.0f };
			multiply(proj, view, shadowMat);

			glPushAttrib(GL_ALL_ATTRIB_BITS);
			glMatrixMode(GL_PROJECTION);
			glPushMatrix();
			glLoadMatrixf(proj);
			glMatrixMode(GL_MODELVIEW);
			glPushMatrix();
			glLoadMatrixf(view);
			rtgl::BindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
			glViewport(0, 0, SH_SIZE, SH_SIZE);
			glDepthMask(true);
			glClear(GL_DEPTH_BUFFER_BIT);
			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_LEQUAL);
			glDisable(GL_CULL_FACE);
			glDisable(GL_BLEND);
			glDisable(GL_FOG);
			glEnable(GL_ALPHA_TEST);
			glAlphaFunc(GL_GREATER, 0.1f);
			glColorMask(false, false, false, false);
			g_rtShadowPass = true;
			EntityRenderDispatcher &erd = EntityRenderDispatcher::instance;
			if (erd.options != nullptr && erd.textures != nullptr)
			{
				EntityRenderDispatcher::xOff = cw[0];
				EntityRenderDispatcher::yOff = cw[1];
				EntityRenderDispatcher::zOff = cw[2];
				double reach = SH_R * 1.45;
				for (const auto &sp : level.entities)
				{
					Entity *e = sp.get();
					if (e == nullptr || e->removed || e->isInvisible())
						continue;
					double dx = e->x - cw[0], dz = e->z - cw[2];
					if (dx * dx + dz * dz > reach * reach || std::fabs(e->y - cw[1]) > 64.0)
						continue;
					if (!level.hasChunkAt(static_cast<int>(std::floor(e->x)), static_cast<int>(std::floor(e->y)), static_cast<int>(std::floor(e->z))))
						continue;
					erd.render(*e, a);
				}
			}
			g_rtShadowPass = false;
			glColorMask(true, true, true, true);
			rtgl::BindFramebuffer(GL_FRAMEBUFFER, 0);
			glMatrixMode(GL_PROJECTION);
			glPopMatrix();
			glMatrixMode(GL_MODELVIEW);
			glPopMatrix();
			glPopAttrib();
			glBindTexture(GL_TEXTURE_2D, 0);
			shadowOn = 1;
		}
	}

	// тени от мобов и игроков: эллипсоиды по их рамке (у двуногих туловище и голова отдельно),
	// ближайшие к камере, координаты от блока камеры
	const int MAX_ENT = 32;
	float entC[MAX_ENT * 4] = {}, entR[MAX_ENT * 4] = {};
	int entCount = 0;
	{
		struct Near { float d2; Entity *e; };
		std::vector<Near> near;
		double cx = camBlock[0] + camFrac[0], cy = camBlock[1] + camFrac[1], cz = camBlock[2] + camFrac[2];
		for (const auto &sp : level.entities)
		{
			Entity *e = sp.get();
			if (e == nullptr || e->removed || dynamic_cast<Mob *>(e) == nullptr)
				continue;
			double dx = e->x - cx, dy = e->y - cy, dz = e->z - cz;
			double d2 = dx * dx + dy * dy + dz * dz;
			if (d2 < 64.0 * 64.0)
				near.push_back({ static_cast<float>(d2), e });
		}
		std::sort(near.begin(), near.end(), [](const Near &l, const Near &r) { return l.d2 < r.d2; });
		for (const Near &n : near)
		{
			Entity &e = *n.e;
			// положение между тиками, как его рисует игра
			double ox = (e.xo + (e.x - e.xo) * a) - e.x;
			double oy = (e.yo + (e.y - e.yo) * a) - e.y;
			double oz = (e.zo + (e.z - e.zo) * a) - e.z;
			double x0 = e.bb.x0 + ox - camBlock[0], y0 = e.bb.y0 + oy - camBlock[1], z0 = e.bb.z0 + oz - camBlock[2];
			double x1 = e.bb.x1 + ox - camBlock[0], y1 = e.bb.y1 + oy - camBlock[1], z1 = e.bb.z1 + oz - camBlock[2];
			double w = std::max(x1 - x0, z1 - z0), h = y1 - y0;
			if (h <= 0.05 || w <= 0.05)
				continue;
			double mx = (x0 + x1) * 0.5, mz = (z0 + z1) * 0.5;
			auto put = [&](double px, double py, double pz, double rx, double ry, double rz)
			{
				if (entCount >= MAX_ENT)
					return;
				float *c = entC + entCount * 4, *r = entR + entCount * 4;
				c[0] = static_cast<float>(px); c[1] = static_cast<float>(py); c[2] = static_cast<float>(pz);
				r[0] = static_cast<float>(rx); r[1] = static_cast<float>(ry); r[2] = static_cast<float>(rz);
				entCount++;
			};
			if (h > w * 2.0)
			{
				// двуногий: туловище с ногами и голова
				double bodyH = h * 0.74;
				put(mx, y0 + bodyH * 0.5, mz, w * 0.50, bodyH * 0.5, w * 0.50);
				put(mx, y0 + bodyH + (h - bodyH) * 0.5, mz, w * 0.40, (h - bodyH) * 0.55, w * 0.40);
			}
			else
				put(mx, y0 + h * 0.5, mz, (x1 - x0) * 0.5, h * 0.5, (z1 - z0) * 0.5);
			if (entCount >= MAX_ENT)
				break;
		}
	}

	glViewport(0, 0, width, height);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(false);
	glDisable(GL_BLEND);
	glDisable(GL_CULL_FACE);
	glDisable(GL_FOG);
	glDisable(GL_ALPHA_TEST);
	rtgl::BindVertexArray(vao);

	// туман, которым игра покрыла мир (setupFog(0) в renderLevel)
	float fogColor[4] = {}, fogStart = 0.0f, fogEnd = 0.0f, fogDensity = 0.0f;
	GLint fogMode = 0;
	glGetFloatv(GL_FOG_COLOR, fogColor);
	glGetFloatv(GL_FOG_START, &fogStart);
	glGetFloatv(GL_FOG_END, &fogEnd);
	glGetIntegerv(GL_FOG_MODE, &fogMode);
	glGetFloatv(GL_FOG_DENSITY, &fogDensity);
	if (fogMode != GL_LINEAR)
		fogStart = fogEnd = 0.0f;

	glActiveTexture(GL_TEXTURE0 + 1);
	glBindTexture(GL_TEXTURE_2D, colorTex);
	glActiveTexture(GL_TEXTURE0 + 2);
	glBindTexture(GL_TEXTURE_2D, depthTex);
	glActiveTexture(GL_TEXTURE0 + 3);
	glBindTexture(GL_TEXTURE_2D, opaqueColor);
	glActiveTexture(GL_TEXTURE0 + 4);
	glBindTexture(GL_TEXTURE_2D, opaqueDepth);
	glActiveTexture(GL_TEXTURE0 + 5);
	glBindTexture(GL_TEXTURE_3D, voxTex);
	glActiveTexture(GL_TEXTURE0 + 6);
	glBindTexture(GL_TEXTURE_2D, lutTex);
	glActiveTexture(GL_TEXTURE0 + 7);
	glBindTexture(GL_TEXTURE_2D, mc.textures.loadTexture(u"/terrain.png"));
	glActiveTexture(GL_TEXTURE0 + 8);
	glBindTexture(GL_TEXTURE_3D, noiseTex);
	glActiveTexture(GL_TEXTURE0 + 9);
	glBindTexture(GL_TEXTURE_2D, albedoTex);
	glActiveTexture(GL_TEXTURE0 + 18);
	glBindTexture(GL_TEXTURE_2D, shadowOn ? shadowTex : 0);

	// метки смены света, относительно камеры; старые выбрасываем
	float kick[32] = {};
	int kickN = 0;
	{
		Uint32 now = SDL_GetTicks();
		int keep = 0;
		for (int i = 0; i < g_kickN; i++)
			if (now - g_kicks[i].t < KICK_MS)
				g_kicks[keep++] = g_kicks[i];
		g_kickN = keep;
		for (int i = 0; i < g_kickN; i++)
		{
			kick[kickN * 4 + 0] = static_cast<float>(g_kicks[i].x - camBlock[0]) + 0.5f;
			kick[kickN * 4 + 1] = static_cast<float>(g_kicks[i].y - camBlock[1]) + 0.5f;
			kick[kickN * 4 + 2] = static_cast<float>(g_kicks[i].z - camBlock[2]) + 0.5f;
			kick[kickN * 4 + 3] = 1.0f;
			kickN++;
		}
	}

	auto common = [&](GLuint prog)
	{
		auto loc = [&](const char *n) { return glGetUniformLocation(prog, n); };
		const char *names2d[] = { "uScene", "uDepth", "uOpaque", "uOpaqueDepth" };
		for (int i = 0; i < 4; i++)
			glUniform1i(loc(names2d[i]), 1 + i);
		glUniform1i(loc("uVox"), 5);
		glUniform1i(loc("uLut"), 6);
		glUniform1i(loc("uAtlas"), 7);
		glUniform1i(loc("uNoise"), 8);
		glUniform1i(loc("uAlbedo"), 9);
		glUniform1i(loc("uGi"), 10);
		glUniform1i(loc("uGeom"), 11);
		glUniform1i(loc("uGiHist"), 12);
		glUniform1i(loc("uGeomHist"), 13);
		glUniform1i(loc("uSkyLut"), 14);
		glUniform1i(loc("uTransLut"), 15);
		glUniform1i(loc("uMsLut"), 16);
		glUniformMatrix4fv(loc("uInvProj"), 1, GL_FALSE, invProj);
		glUniformMatrix4fv(loc("uInvView"), 1, GL_FALSE, invView);
		glUniformMatrix4fv(loc("uViewProj"), 1, GL_FALSE, viewProj);
		glUniform3i(loc("uCamBlock"), camBlock[0], camBlock[1], camBlock[2]);
		glUniform3fv(loc("uCamFrac"), 1, camFrac);
		glUniform3fv(loc("uSunDir"), 1, sun);
		glUniform3fv(loc("uSkyColor"), 1, skyColor);
		glUniform1f(loc("uFogDensity"), fogMode == GL_EXP ? fogDensity : 0.0f);
		glUniform3fv(loc("uFogColor"), 1, fogColor);
		glUniform2f(loc("uFogRange"), fogStart, fogEnd);
		glUniform1f(loc("uRain"), rain);
		glUniform1f(loc("uWet"), wet);
		glUniform1f(loc("uTime"), time);
		glUniform1i(loc("uUnderwater"), underwater ? 1 : 0);
		glUniform2f(loc("uTexel"), 1.0f / width, 1.0f / height);
		glUniform1i(loc("uFrame"), frame);
		glUniform1i(loc("uDimension"), level.dimension->id);
		glUniform4fv(loc("uEntC"), MAX_ENT, entC);
		glUniform4fv(loc("uEntR"), MAX_ENT, entR);
		glUniform1i(loc("uEntCount"), entCount);
		glUniform1i(loc("uEntShadow"), 18);
		glUniform1i(loc("uEntShadowOn"), shadowOn);
		glUniformMatrix4fv(loc("uEntShadowMat"), 1, GL_FALSE, shadowMat);
		glUniform4fv(loc("uKick"), 8, kick);
		glUniform1i(loc("uKickCount"), kickN);
	};

	// 0: атмосфера. пропускание и многократное рассеяние зависят только от погоды
	if (std::fabs(rain - atmoRain) > 0.01f)
	{
		atmoRain = rain;
		glActiveTexture(GL_TEXTURE0 + 15);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE0 + 16);
		glBindTexture(GL_TEXTURE_2D, 0);
		rtgl::BindFramebuffer(GL_FRAMEBUFFER, transFbo);
		glViewport(0, 0, 256, 64);
		glUseProgram(transProgram);
		common(transProgram);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glActiveTexture(GL_TEXTURE0 + 15);
		glBindTexture(GL_TEXTURE_2D, transTex);
		rtgl::BindFramebuffer(GL_FRAMEBUFFER, msFbo);
		glViewport(0, 0, 32, 32);
		glUseProgram(msProgram);
		common(msProgram);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
	glActiveTexture(GL_TEXTURE0 + 15);
	glBindTexture(GL_TEXTURE_2D, transTex);
	glActiveTexture(GL_TEXTURE0 + 16);
	glBindTexture(GL_TEXTURE_2D, msTex);
	glActiveTexture(GL_TEXTURE0 + 14);
	glBindTexture(GL_TEXTURE_2D, 0);
	// небо вокруг камеры
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, skyFbo);
	glViewport(0, 0, SKY_W, SKY_H);
	glUseProgram(skyProgram);
	common(skyProgram);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glActiveTexture(GL_TEXTURE0 + 14);
	glBindTexture(GL_TEXTURE_2D, skyTex);

	// 1: непрямой свет в половинном разрешении (только верхний мир), копится с прошлых кадров
	int cur = giCur, prev = giCur ^ 1;
	bool gi = level.dimension->id == 0;
	if (gi)
	{
		int jump = std::abs(camBlock[0] - prevCamBlock[0]) + std::abs(camBlock[1] - prevCamBlock[1]) + std::abs(camBlock[2] - prevCamBlock[2]);
		bool valid = histValid && prevLevel == &level && jump < 48;
		rtgl::BindFramebuffer(GL_FRAMEBUFFER, giFbo[cur]);
		glViewport(0, 0, giW, giH);
		glUseProgram(giProgram);
		glActiveTexture(GL_TEXTURE0 + 12);
		glBindTexture(GL_TEXTURE_2D, giTex[prev]);
		glActiveTexture(GL_TEXTURE0 + 13);
		glBindTexture(GL_TEXTURE_2D, geomTex[prev]);
		common(giProgram);
		float off[3];
		for (int i = 0; i < 3; i++)
			off[i] = static_cast<float>(camBlock[i] - prevCamBlock[i]) - prevCamFrac[i];
		glUniformMatrix4fv(glGetUniformLocation(giProgram, "uPrevViewProj"), 1, GL_FALSE, prevViewProj);
		glUniform3fv(glGetUniformLocation(giProgram, "uPrevOffset"), 1, off);
		glUniform1i(glGetUniformLocation(giProgram, "uHistValid"), valid ? 1 : 0);
		glUniform1i(glGetUniformLocation(giProgram, "uBounceGi"), 12);
		glUniform1i(glGetUniformLocation(giProgram, "uBounceGeom"), 13);
		glUniformMatrix4fv(glGetUniformLocation(giProgram, "uBounceViewProj"), 1, GL_FALSE, prevViewProj);
		glUniform3fv(glGetUniformLocation(giProgram, "uBounceOffset"), 1, off);
		glUniform1i(glGetUniformLocation(giProgram, "uBounceOk"), valid ? 1 : 0);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glActiveTexture(GL_TEXTURE0 + 12);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE0 + 13);
		glBindTexture(GL_TEXTURE_2D, 0);

		// шумодав: три прохода à-trous (шаг 1, 2, 4) по накопленному свету; история остаётся сырой
		glUseProgram(atrousProgram);
		common(atrousProgram);
		glActiveTexture(GL_TEXTURE0 + 11);
		glBindTexture(GL_TEXTURE_2D, geomTex[cur]);
		glUniform1i(glGetUniformLocation(atrousProgram, "uSrc"), 17);
		for (int it = 0; it < 3; it++)
		{
			glActiveTexture(GL_TEXTURE0 + 17);
			glBindTexture(GL_TEXTURE_2D, it == 0 ? giTex[cur] : atrousTex[(it - 1) & 1]);
			rtgl::BindFramebuffer(GL_FRAMEBUFFER, atrousFbo[it & 1]);
			glUniform1i(glGetUniformLocation(atrousProgram, "uStep"), 1 << it);
			glDrawArrays(GL_TRIANGLES, 0, 3);
		}
		glActiveTexture(GL_TEXTURE0 + 17);
		glBindTexture(GL_TEXTURE_2D, 0);

		std::copy(viewProj, viewProj + 16, prevViewProj);
		std::copy(camBlock, camBlock + 3, prevCamBlock);
		std::copy(camFrac, camFrac + 3, prevCamFrac);
		prevLevel = &level;
		histValid = true;
		giCur = prev;
	}
	else
		histValid = false;
	glActiveTexture(GL_TEXTURE0 + 10);
	glBindTexture(GL_TEXTURE_2D, gi ? atrousTex[0] : giTex[cur]);
	glActiveTexture(GL_TEXTURE0 + 11);
	glBindTexture(GL_TEXTURE_2D, geomTex[cur]);

	// 2: кадр в HDR
	glViewport(0, 0, width, height);
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, hdrFbo);
	glUseProgram(program);
	common(program);
	{
		const float negFrac[3] = { -camFrac[0], -camFrac[1], -camFrac[2] };
		glUniform1i(glGetUniformLocation(program, "uBounceGi"), 10);
		glUniform1i(glGetUniformLocation(program, "uBounceGeom"), 11);
		glUniformMatrix4fv(glGetUniformLocation(program, "uBounceViewProj"), 1, GL_FALSE, viewProj);
		glUniform3fv(glGetUniformLocation(program, "uBounceOffset"), 1, negFrac);
		glUniform1i(glGetUniformLocation(program, "uBounceOk"), gi ? 1 : 0);
	}
	glDrawArrays(GL_TRIANGLES, 0, 3);
	frame++;

	// 3: TAA - кадр со сдвигом на долю пикселя смешивается с перепроецированной историей
	{
		double cam[3] = { camBlock[0] + static_cast<double>(camFrac[0]), camBlock[1] + static_cast<double>(camFrac[1]), camBlock[2] + static_cast<double>(camFrac[2]) };
		float off[3];
		double jump = 0.0;
		for (int i = 0; i < 3; i++)
		{
			off[i] = static_cast<float>(cam[i] - taaPrevCam[i]);
			jump += std::fabs(cam[i] - taaPrevCam[i]);
		}
		bool valid = taaValid && prevTaaLevel == &level && jump < 8.0;
		int tcur = taaCur, tprev = taaCur ^ 1;
		rtgl::BindFramebuffer(GL_FRAMEBUFFER, taaFbo[tcur]);
		glUseProgram(taaProgram);
		common(taaProgram);
		glActiveTexture(GL_TEXTURE0 + 1);
		glBindTexture(GL_TEXTURE_2D, hdrTex);
		glActiveTexture(GL_TEXTURE0 + 17);
		glBindTexture(GL_TEXTURE_2D, taaTex[tprev]);
		glUniform1i(glGetUniformLocation(taaProgram, "uCur"), 1);
		glUniform1i(glGetUniformLocation(taaProgram, "uHist"), 17);
		glUniformMatrix4fv(glGetUniformLocation(taaProgram, "uPrevVP"), 1, GL_FALSE, taaPrevVP);
		glUniform3fv(glGetUniformLocation(taaProgram, "uPrevOff"), 1, off);
		glUniform2f(glGetUniformLocation(taaProgram, "uJit"), jitterNdc[0], jitterNdc[1]);
		glUniform1i(glGetUniformLocation(taaProgram, "uTaaValid"), valid ? 1 : 0);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glActiveTexture(GL_TEXTURE0 + 17);
		glBindTexture(GL_TEXTURE_2D, 0);
		// история на следующий кадр - матрица без сдвига
		for (int c = 0; c < 4; c++)
		{
			taaPrevVP[c * 4 + 0] = viewProj[c * 4 + 0] - jitterNdc[0] * viewProj[c * 4 + 3];
			taaPrevVP[c * 4 + 1] = viewProj[c * 4 + 1] - jitterNdc[1] * viewProj[c * 4 + 3];
			taaPrevVP[c * 4 + 2] = viewProj[c * 4 + 2];
			taaPrevVP[c * 4 + 3] = viewProj[c * 4 + 3];
		}
		std::copy(cam, cam + 3, taaPrevCam);
		prevTaaLevel = &level;
		taaValid = true;
		taaCur = tprev;
		glActiveTexture(GL_TEXTURE0 + 1);
		glBindTexture(GL_TEXTURE_2D, taaTex[tcur]);
		rtgl::GenerateMipmap(GL_TEXTURE_2D);
	}
	float night = clampf((-sun[1] - 0.02f) / 0.15f, 0.0f, 1.0f);

	// 4: экспозиция, свечение из мип-уровней, тональная кривая, в экран
	if (gi)
	{
		// адаптация глаза: новая экспозиция из прошлой и яркости этого кадра
		int levels = 0;
		for (int s = std::max(width, height); s > 1; s >>= 1)
			levels++;
		rtgl::BindFramebuffer(GL_FRAMEBUFFER, expFbo[expCur ^ 1]);
		glViewport(0, 0, 1, 1);
		glUseProgram(adaptProgram);
		glActiveTexture(GL_TEXTURE0 + 2);
		glBindTexture(GL_TEXTURE_2D, expTex[expCur]);
		glUniform1i(glGetUniformLocation(adaptProgram, "uHdr"), 1);
		glUniform1i(glGetUniformLocation(adaptProgram, "uPrev"), 2);
		glUniform1f(glGetUniformLocation(adaptProgram, "uTopLevel"), static_cast<float>(levels));
		glUniform1f(glGetUniformLocation(adaptProgram, "uRate"), 0.035f);
		glUniform1f(glGetUniformLocation(adaptProgram, "uNight"), night);
		// небо у глаза (0 - под землёй), сглажено: при входе в пещеру глаз привыкает постепенно
		static float eyeSky = 1.0f;
		{
			float raw = level.getBrightness(LightLayer::Sky, camBlock[0], camBlock[1], camBlock[2]) / 15.0f;
			if (camBlock[1] >= 128)
				raw = 1.0f;
			eyeSky += (raw - eyeSky) * 0.04f;
		}
		glUniform1f(glGetUniformLocation(adaptProgram, "uEyeSky"), eyeSky);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		expCur ^= 1;
		glViewport(0, 0, width, height);
	}
	glActiveTexture(GL_TEXTURE0 + 2);
	glBindTexture(GL_TEXTURE_2D, expTex[expCur]);
	rtgl::BindFramebuffer(GL_FRAMEBUFFER, 0);
	glUseProgram(finalProgram);
	glUniform1i(glGetUniformLocation(finalProgram, "uHdr"), 1);
	glUniform1i(glGetUniformLocation(finalProgram, "uExpTex"), 2);
	glUniform1f(glGetUniformLocation(finalProgram, "uExposure"), gi ? 0.0f : 1.2f);
	glUniform1f(glGetUniformLocation(finalProgram, "uNight"), night);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	rtgl::BindVertexArray(0);
	glUseProgram(0);
	for (int unit = 18; unit >= 1; unit--)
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
void RayTracer::beginRain() {}
void RayTracer::projectionJitter(int, int, float &jx, float &jy) const { jx = jy = 0.0f; }
void RayTracer::endRain() {}
void RayTracer::captureOpaque() {}
void RayTracer::beginTerrain() {}
void RayTracer::endTerrain() {}
void RayTracer::markDirty(int, int, int, int) {}

#endif
