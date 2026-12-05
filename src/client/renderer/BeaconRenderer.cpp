#include "client/renderer/BeaconRenderer.h"

#include <cmath>

#include "OpenGL.h"
#include "client/renderer/Tesselator.h"
#include "client/renderer/Textures.h"
#include "util/Mth.h"
#include "world/level/tile/entity/BeaconTileEntity.h"

namespace BeaconRenderer
{

static const double PI = 3.141592653589793;

void render(BeaconTileEntity &beacon, long_t levelTime, double x, double y, double z, float a, Textures &textures)
{
	float scale = beacon.getBeamAngle();
	if (scale <= 0.0f)
		return;
	Tesselator &t = Tesselator::instance;
	glBindTexture(GL_TEXTURE_2D, textures.loadTexture(u"/misc/beam.png"));
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glDisable(GL_LIGHTING);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	float time = static_cast<float>(levelTime) + a;
	float scroll = -time * 0.2f - static_cast<float>(Mth::floor(-time * 0.1f));
	const int_t rings = 1;
	double spin = time * 0.025 * (1.0 - (rings & 1) * 2.5);

	// the turning inner beam
	t.begin();
	t.color(255, 255, 255, 32);
	double radius = rings * 0.2;
	double ax = 0.5 + std::cos(spin + PI * 3.0 / 4.0) * radius;
	double az = 0.5 + std::sin(spin + PI * 3.0 / 4.0) * radius;
	double bx = 0.5 + std::cos(spin + PI / 4.0) * radius;
	double bz = 0.5 + std::sin(spin + PI / 4.0) * radius;
	double cx = 0.5 + std::cos(spin + PI * 5.0 / 4.0) * radius;
	double cz = 0.5 + std::sin(spin + PI * 5.0 / 4.0) * radius;
	double dx = 0.5 + std::cos(spin + PI * 7.0 / 4.0) * radius;
	double dz = 0.5 + std::sin(spin + PI * 7.0 / 4.0) * radius;
	double height = 256.0f * scale;
	double u0 = 0.0, u1 = 1.0;
	double v0 = -1.0f + scroll;
	double v1 = height * (0.5 / radius) + v0;
	t.vertexUV(x + ax, y + height, z + az, u1, v1);
	t.vertexUV(x + ax, y, z + az, u1, v0);
	t.vertexUV(x + bx, y, z + bz, u0, v0);
	t.vertexUV(x + bx, y + height, z + bz, u0, v1);
	t.vertexUV(x + dx, y + height, z + dz, u1, v1);
	t.vertexUV(x + dx, y, z + dz, u1, v0);
	t.vertexUV(x + cx, y, z + cz, u0, v0);
	t.vertexUV(x + cx, y + height, z + cz, u0, v1);
	t.vertexUV(x + bx, y + height, z + bz, u1, v1);
	t.vertexUV(x + bx, y, z + bz, u1, v0);
	t.vertexUV(x + dx, y, z + dz, u0, v0);
	t.vertexUV(x + dx, y + height, z + dz, u0, v1);
	t.vertexUV(x + cx, y + height, z + cz, u1, v1);
	t.vertexUV(x + cx, y, z + cz, u1, v0);
	t.vertexUV(x + ax, y, z + az, u0, v0);
	t.vertexUV(x + ax, y + height, z + az, u0, v1);
	t.end();

	// the soft outer glow
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	t.begin();
	t.color(255, 255, 255, 32);
	const double lo = 0.2, hi = 0.8;
	double gv0 = -1.0f + scroll;
	double gv1 = height + gv0;
	t.vertexUV(x + lo, y + height, z + lo, u1, gv1);
	t.vertexUV(x + lo, y, z + lo, u1, gv0);
	t.vertexUV(x + hi, y, z + lo, u0, gv0);
	t.vertexUV(x + hi, y + height, z + lo, u0, gv1);
	t.vertexUV(x + hi, y + height, z + hi, u1, gv1);
	t.vertexUV(x + hi, y, z + hi, u1, gv0);
	t.vertexUV(x + lo, y, z + hi, u0, gv0);
	t.vertexUV(x + lo, y + height, z + hi, u0, gv1);
	t.vertexUV(x + hi, y + height, z + lo, u1, gv1);
	t.vertexUV(x + hi, y, z + lo, u1, gv0);
	t.vertexUV(x + hi, y, z + hi, u0, gv0);
	t.vertexUV(x + hi, y + height, z + hi, u0, gv1);
	t.vertexUV(x + lo, y + height, z + hi, u1, gv1);
	t.vertexUV(x + lo, y, z + hi, u1, gv0);
	t.vertexUV(x + lo, y, z + lo, u0, gv0);
	t.vertexUV(x + lo, y + height, z + lo, u0, gv1);
	t.end();
	glEnable(GL_LIGHTING);
	glEnable(GL_TEXTURE_2D);
	glDepthMask(GL_TRUE);
	// the port draws later tile entities with culling on and normal blending
	glEnable(GL_CULL_FACE);
	glDisable(GL_BLEND);
}

}
