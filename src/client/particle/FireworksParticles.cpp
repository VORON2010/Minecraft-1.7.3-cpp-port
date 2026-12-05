#include "client/particle/FireworksParticles.h"

#include <cmath>

#include "client/particle/ParticleEngine.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "util/Memory.h"
#include "util/Mth.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"

namespace FireworksParticles
{

static const double PI = 3.141592653589793;

Spark::Spark(Level &level, double x, double y, double z, double xa, double ya, double za, ParticleEngine &engine)
	: Particle(level, x, y, z, 0.0, 0.0, 0.0), engine(engine)
{
	xd = xa;
	yd = ya;
	zd = za;
	size *= 0.75f;
	lifetime = 48 + random.nextInt(12);
	noPhysics = false;
}

void Spark::setColorRgb(int_t color)
{
	setColor(((color & 0xFF0000) >> 16) / 255.0f, ((color & 0xFF00) >> 8) / 255.0f, (color & 0xFF) / 255.0f);
}

void Spark::setFade(int_t color)
{
	fadeR = ((color & 0xFF0000) >> 16) / 255.0f;
	fadeG = ((color & 0xFF00) >> 8) / 255.0f;
	fadeB = (color & 0xFF) / 255.0f;
	fade = true;
}

void Spark::render(Tesselator &t, float a, float xa, float ya, float za, float xa2, float za2)
{
	if (!flicker || age < lifetime / 3 || (age + lifetime) / 3 % 2 == 0)
		Particle::render(t, a, xa, ya, za, xa2, za2);
}

void Spark::tick()
{
	xo = x;
	yo = y;
	zo = z;
	if (age++ >= lifetime)
		remove();
	if (age > lifetime / 2)
	{
		alpha = 1.0f - (static_cast<float>(age) - static_cast<float>(lifetime / 2)) / static_cast<float>(lifetime);
		if (fade)
		{
			rCol += (fadeR - rCol) * 0.2f;
			gCol += (fadeG - gCol) * 0.2f;
			bCol += (fadeB - bCol) * 0.2f;
		}
	}
	setTex(baseTex + (7 - age * 8 / lifetime));
	yd -= 0.004;
	move(xd, yd, zd);
	xd *= 0.91f;
	yd *= 0.91f;
	zd *= 0.91f;
	if (onGround)
	{
		xd *= 0.7f;
		zd *= 0.7f;
	}
	if (trail && age < lifetime / 2 && (age + lifetime) % 2 == 0)
	{
		auto spark = std::make_unique<Spark>(level, x, y, z, 0.0, 0.0, 0.0, engine);
		spark->setColor(rCol, gCol, bCol);
		spark->age = spark->lifetime / 2;
		if (fade)
		{
			spark->fade = true;
			spark->fadeR = fadeR;
			spark->fadeG = fadeG;
			spark->fadeB = fadeB;
		}
		spark->flicker = flicker;
		engine.add(std::move(spark));
	}
}

Overlay::Overlay(Level &level, double x, double y, double z) : Particle(level, x, y, z, 0.0, 0.0, 0.0)
{
	xd = yd = zd = 0.0;
	lifetime = 4;
}

void Overlay::render(Tesselator &t, float a, float xa, float ya, float za, float xa2, float za2)
{
	const float u1 = 0.25f, u0 = u1 + 0.25f;
	const float v1 = 0.125f, v0 = v1 + 0.25f;
	float r = 7.1f * Mth::sin((age + a - 1.0f) * 0.25f * static_cast<float>(PI));
	alpha = 0.6f - (age + a - 1.0f) * 0.25f * 0.5f;
	float px = static_cast<float>(xo + (x - xo) * a - xOff);
	float py = static_cast<float>(yo + (y - yo) * a - yOff);
	float pz = static_cast<float>(zo + (z - zo) * a - zOff);
	t.color(rCol, gCol, bCol, alpha);
	t.vertexUV(px - xa * r - xa2 * r, py - ya * r, pz - za * r - za2 * r, u0, v0);
	t.vertexUV(px - xa * r + xa2 * r, py + ya * r, pz - za * r + za2 * r, u0, v1);
	t.vertexUV(px + xa * r + xa2 * r, py + ya * r, pz + za * r + za2 * r, u1, v1);
	t.vertexUV(px + xa * r - xa2 * r, py - ya * r, pz + za * r - za2 * r, u1, v0);
}

Starter::Starter(Level &level, double x, double y, double z, double xa, double ya, double za, ParticleEngine &engine, const CompoundTag *fireworks)
	: Particle(level, x, y, z, 0.0, 0.0, 0.0), engine(engine)
{
	xd = xa;
	yd = ya;
	zd = za;
	lifetime = 8;
	if (fireworks == nullptr)
		return;
	explosions = fireworks->getList(u"Explosions");
	if (explosions == nullptr || explosions->size() == 0)
	{
		explosions = nullptr;
		return;
	}
	lifetime = explosions->size() * 2 - 1;
	for (int_t i = 0; i < explosions->size(); ++i)
	{
		auto explosion = std::dynamic_pointer_cast<CompoundTag>(explosions->get(i));
		if (explosion != nullptr && explosion->getBoolean(u"Flicker"))
		{
			twinkleDelay = true;
			lifetime += 15;
			break;
		}
	}
}

bool Starter::isFarAway()
{
	if (level.players.empty() || level.players.front() == nullptr)
		return true;
	return !(level.players.front()->distanceToSqr(x, y, z) < 256.0);
}

void Starter::tick()
{
	if (life == 0 && explosions != nullptr)
	{
		bool far = isFarAway();
		bool large = explosions->size() >= 3;
		if (!large)
			for (int_t i = 0; i < explosions->size(); ++i)
			{
				auto explosion = std::dynamic_pointer_cast<CompoundTag>(explosions->get(i));
				if (explosion != nullptr && explosion->getByte(u"Type") == 1)
				{
					large = true;
					break;
				}
			}
		jstring sound = jstring(u"fireworks.") + (large ? u"largeBlast" : u"blast") + (far ? u"_far" : u"");
		level.playSoundEffect(x, y, z, sound, 20.0f, 0.95f + random.nextFloat() * 0.1f);
	}
	if (life % 2 == 0 && explosions != nullptr && life / 2 < explosions->size())
	{
		auto explosion = std::dynamic_pointer_cast<CompoundTag>(explosions->get(life / 2));
		if (explosion != nullptr)
		{
			byte_t type = explosion->getByte(u"Type");
			bool hasTrail = explosion->getBoolean(u"Trail");
			bool hasFlicker = explosion->getBoolean(u"Flicker");
			std::vector<int_t> colors = explosion->getIntArray(u"Colors");
			std::vector<int_t> fadeColors = explosion->getIntArray(u"FadeColors");
			if (colors.empty())
				colors.push_back(0);
			if (type == 1)
				createBall(0.5, 4, colors, fadeColors, hasTrail, hasFlicker);
			else if (type == 2)
			{
				static const double star[6][2] = {
					{0.0, 1.0}, {0.3455, 0.309}, {0.9511, 0.309}, {0.3795918367346939, -0.12653061224489795}, {0.6122448979591837, -0.8040816326530612}, {0.0, -0.35918367346938773}};
				createShape(0.5, star, 6, colors, fadeColors, hasTrail, hasFlicker, false);
			}
			else if (type == 3)
			{
				static const double creeper[12][2] = {
					{0.0, 0.2}, {0.2, 0.2}, {0.2, 0.6}, {0.6, 0.6}, {0.6, 0.2}, {0.2, 0.2}, {0.2, 0.0}, {0.4, 0.0}, {0.4, -0.6}, {0.2, -0.6}, {0.2, -0.4}, {0.0, -0.4}};
				createShape(0.5, creeper, 12, colors, fadeColors, hasTrail, hasFlicker, true);
			}
			else if (type == 4)
				createBurst(colors, fadeColors, hasTrail, hasFlicker);
			else
				createBall(0.25, 2, colors, fadeColors, hasTrail, hasFlicker);
			int_t first = colors[0];
			auto flash = std::make_unique<Overlay>(level, x, y, z);
			flash->setColor(((first & 0xFF0000) >> 16) / 255.0f, ((first & 0xFF00) >> 8) / 255.0f, (first & 0xFF) / 255.0f);
			engine.add(std::move(flash));
		}
	}
	++life;
	if (life > lifetime)
	{
		if (twinkleDelay)
		{
			bool far = isFarAway();
			level.playSoundEffect(x, y, z, far ? u"fireworks.twinkle_far" : u"fireworks.twinkle", 20.0f, 0.9f + random.nextFloat() * 0.15f);
		}
		remove();
	}
}

void Starter::create(double px, double py, double pz, double xa, double ya, double za, const std::vector<int_t> &colors, const std::vector<int_t> &fadeColors, bool hasTrail, bool hasFlicker)
{
	auto spark = std::make_unique<Spark>(level, px, py, pz, xa, ya, za, engine);
	spark->setTrail(hasTrail);
	spark->setFlicker(hasFlicker);
	spark->setColorRgb(colors[random.nextInt(static_cast<int_t>(colors.size()))]);
	if (!fadeColors.empty())
		spark->setFade(fadeColors[random.nextInt(static_cast<int_t>(fadeColors.size()))]);
	engine.add(std::move(spark));
}

void Starter::createBall(double size, int_t amount, const std::vector<int_t> &colors, const std::vector<int_t> &fadeColors, bool hasTrail, bool hasFlicker)
{
	for (int_t i = -amount; i <= amount; ++i)
		for (int_t j = -amount; j <= amount; ++j)
			for (int_t k = -amount; k <= amount; ++k)
			{
				double vx = j + (random.nextDouble() - random.nextDouble()) * 0.5;
				double vy = i + (random.nextDouble() - random.nextDouble()) * 0.5;
				double vz = k + (random.nextDouble() - random.nextDouble()) * 0.5;
				double length = Mth::sqrt(static_cast<float>(vx * vx + vy * vy + vz * vz)) / size + random.nextGaussian() * 0.05;
				create(x, y, z, vx / length, vy / length, vz / length, colors, fadeColors, hasTrail, hasFlicker);
				if (i != -amount && i != amount && j != -amount && j != amount)
					k += amount * 2 - 1;
			}
}

void Starter::createShape(double size, const double pattern[][2], int_t points, const std::vector<int_t> &colors, const std::vector<int_t> &fadeColors, bool hasTrail, bool hasFlicker, bool keepShape)
{
	double startX = pattern[0][0];
	double startY = pattern[0][1];
	create(x, y, z, startX * size, startY * size, 0.0, colors, fadeColors, hasTrail, hasFlicker);
	float turn = random.nextFloat() * static_cast<float>(PI);
	double spread = keepShape ? 0.034 : 0.34;
	for (int_t copy = 0; copy < 3; ++copy)
	{
		double angle = turn + static_cast<double>(copy * static_cast<float>(PI)) * spread;
		double prevX = startX;
		double prevY = startY;
		for (int_t p = 1; p < points; ++p)
		{
			double nextX = pattern[p][0];
			double nextY = pattern[p][1];
			for (double step = 0.25; step <= 1.0; step += 0.25)
			{
				double vx = (prevX + (nextX - prevX) * step) * size;
				double vy = (prevY + (nextY - prevY) * step) * size;
				double vz = vx * std::sin(angle);
				vx *= std::cos(angle);
				for (double side = -1.0; side <= 1.0; side += 2.0)
					create(x, y, z, vx * side, vy, vz * side, colors, fadeColors, hasTrail, hasFlicker);
			}
			prevX = nextX;
			prevY = nextY;
		}
	}
}

void Starter::createBurst(const std::vector<int_t> &colors, const std::vector<int_t> &fadeColors, bool hasTrail, bool hasFlicker)
{
	double driftX = random.nextGaussian() * 0.05;
	double driftZ = random.nextGaussian() * 0.05;
	for (int_t i = 0; i < 70; ++i)
	{
		double vx = xd * 0.5 + random.nextGaussian() * 0.15 + driftX;
		double vz = zd * 0.5 + random.nextGaussian() * 0.15 + driftZ;
		double vy = yd * 0.5 + random.nextDouble() * 0.5;
		create(x, y, z, vx, vy, vz, colors, fadeColors, hasTrail, hasFlicker);
	}
}

}
