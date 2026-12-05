#pragma once

#include <memory>

#include "client/particle/Particle.h"

class CompoundTag;
class ListTag;
class ParticleEngine;

// 1.5.2 FireworksParticles: sparks, the flash and the starter that throws them
namespace FireworksParticles
{
	class Spark : public Particle
	{
		int_t baseTex = 160;
		bool trail = false;
		bool flicker = false;
		ParticleEngine &engine;
		float fadeR = 0.0f;
		float fadeG = 0.0f;
		float fadeB = 0.0f;
		bool fade = false;

	public:
		Spark(Level &level, double x, double y, double z, double xa, double ya, double za, ParticleEngine &engine);

		void setTrail(bool value) { trail = value; }
		void setFlicker(bool value) { flicker = value; }
		void setColorRgb(int_t color);
		void setFade(int_t color);
		bool isPushable() override { return false; }
		void render(Tesselator &t, float a, float xa, float ya, float za, float xa2, float za2) override;
		void tick() override;
		float getBrightness(float a) override { (void)a; return 1.0f; }
	};

	class Overlay : public Particle
	{
	public:
		Overlay(Level &level, double x, double y, double z);
		void render(Tesselator &t, float a, float xa, float ya, float za, float xa2, float za2) override;
	};

	class Starter : public Particle
	{
		int_t life = 0;
		ParticleEngine &engine;
		std::shared_ptr<ListTag> explosions;
		bool twinkleDelay = false;

		bool isFarAway();
		void create(double x, double y, double z, double xa, double ya, double za, const std::vector<int_t> &colors, const std::vector<int_t> &fadeColors, bool trail, bool flicker);
		void createBall(double size, int_t amount, const std::vector<int_t> &colors, const std::vector<int_t> &fadeColors, bool trail, bool flicker);
		void createShape(double size, const double pattern[][2], int_t points, const std::vector<int_t> &colors, const std::vector<int_t> &fadeColors, bool trail, bool flicker, bool keepShape);
		void createBurst(const std::vector<int_t> &colors, const std::vector<int_t> &fadeColors, bool trail, bool flicker);

	public:
		Starter(Level &level, double x, double y, double z, double xa, double ya, double za, ParticleEngine &engine, const CompoundTag *fireworks);
		void render(Tesselator &t, float a, float xa, float ya, float za, float xa2, float za2) override {}
		void tick() override;
	};
}
