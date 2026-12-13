#pragma once

#include "java/Type.h"

class Level;
class Biome;
class Random;

class SpawnerAnimals
{
public:
	// spawnRare: 1.5.2 lets animals (the rare category) try only every 400 ticks
	static int_t performSpawning(Level &level, bool spawnHostileMobs, bool spawnPeacefulMobs, bool spawnRare = true);
	static void postProcessSpawnMobs(Level &level, Biome &biome, int_t xo, int_t zo, int_t width, int_t depth, Random &random);
};
