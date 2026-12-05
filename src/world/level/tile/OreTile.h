#pragma once

#include "world/level/tile/Tile.h"

class OreTile : public Tile
{
public:
	OreTile(int_t id, int_t tex);
	int_t getResource(int_t data, Random &random) override;
	int_t getResourceCount(Random &random) override;
	int_t getResourceCountForLootBonus(int_t bonus, Random &random) override;
	int_t getSpawnResourcesAuxValue(int_t data) override;
	// 1.4.7 OreBlock.dropItems: experience when the ore drops an item
	void spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus) override;
};