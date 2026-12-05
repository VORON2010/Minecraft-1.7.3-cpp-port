#pragma once

#include "world/level/tile/Tile.h"

class ItemInstance;

// 1.5.2 FlowerPotBlock: data is the plant inside (0 empty)
class FlowerPotTile : public Tile
{
public:
	explicit FlowerPotTile(int_t id);

	void updateDefaultShape() override;
	bool isSolidRender() override { return false; }
	Shape getRenderShape() override { return SHAPE_FLOWER_POT; }
	bool isCubeShaped() override { return false; }
	bool use(Level &level, int_t x, int_t y, int_t z, Player &player) override;
	bool mayPlace(Level &level, int_t x, int_t y, int_t z) override;
	void neighborChanged(Level &level, int_t x, int_t y, int_t z, int_t tile) override;
	void spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus) override;
	int_t getResource(int_t data, Random &random) override;

	// plant for a data value, or an empty stack
	static ItemInstance getPlant(int_t data);
	static int_t getDataFor(const ItemInstance &stack);
};
