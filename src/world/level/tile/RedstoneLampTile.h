#pragma once

#include "world/level/tile/Tile.h"

// 1.5.2 RedstoneLampBlock: 123 off, 124 on
class RedstoneLampTile : public Tile
{
private:
	bool lit = false;

public:
	RedstoneLampTile(int_t id, bool lit);

	void onPlace(Level &level, int_t x, int_t y, int_t z) override;
	void neighborChanged(Level &level, int_t x, int_t y, int_t z, int_t tile) override;
	void tick(Level &level, int_t x, int_t y, int_t z, Random &random) override;
	int_t getResource(int_t data, Random &random) override;
};
