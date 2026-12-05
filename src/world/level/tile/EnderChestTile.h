#pragma once

#include "world/level/tile/Tile.h"

// 1.5.2 EnderChestBlock
class EnderChestTile : public Tile
{
public:
	explicit EnderChestTile(int_t id);

	bool isSolidRender() override { return false; }
	bool isCubeShaped() override { return false; }
	Shape getRenderShape() override { return SHAPE_ENTITYBLOCK_ANIMATED; }
	int_t getResource(int_t data, Random &random) override;
	int_t getResourceCount(Random &random) override;
	bool isSilkTouchable() override { return true; }
	void setPlacedBy(Level &level, int_t x, int_t y, int_t z, Player &player) override;
	bool use(Level &level, int_t x, int_t y, int_t z, Player &player) override;
	void onPlace(Level &level, int_t x, int_t y, int_t z) override;
	void onRemove(Level &level, int_t x, int_t y, int_t z) override;
	void animateTick(Level &level, int_t x, int_t y, int_t z, Random &random) override;
	void updateDefaultShape() override;
};
