#pragma once

#include "world/level/tile/Tile.h"

class TreeTile : public Tile
{
public:
	static constexpr int_t OAK_TRUNK = 0;
	static constexpr int_t SPRUCE_TRUNK = 1;
	static constexpr int_t BIRCH_TRUNK = 2;
	static constexpr int_t TRUNK_TYPE_MASK = 0x3;

	TreeTile(int_t id);
	
	int_t getResourceCount(Random &random) override;
	int_t getResource(int_t data, Random &random) override;

	void onRemove(Level &level, int_t x, int_t y, int_t z) override;

	int_t getTexture(Facing face, int_t data) override;

	int_t getSpawnResourcesAuxValue(int_t data) override;

	// 1.5.2 LogBlock: data & 12 is the axis (0 up, 4 east-west, 8 north-south)
	Shape getRenderShape() override { return SHAPE_LOG; }
	int_t getPlacementData(Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ, int_t data) override;
};
