#pragma once

#include "world/level/tile/Tile.h"

// 1.5.2 BeaconBlock
class BeaconTile : public Tile
{
public:
	explicit BeaconTile(int_t id);

	bool isSolidRender() override { return false; }
	bool isCubeShaped() override { return false; }
	Shape getRenderShape() override { return SHAPE_BEACON; }
	bool use(Level &level, int_t x, int_t y, int_t z, Player &player) override;
	void onPlace(Level &level, int_t x, int_t y, int_t z) override;
	void onRemove(Level &level, int_t x, int_t y, int_t z) override;
	void setPlacedBy(Level &level, int_t x, int_t y, int_t z, Player &player) override;
};
