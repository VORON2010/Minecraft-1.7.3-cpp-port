#pragma once

#include "world/level/tile/Tile.h"

class SkullTileEntity;

// 1.5.2 SkullBlock: mob heads, three wither skulls on soul sand summon the Wither
class SkullTile : public Tile
{
private:
	bool isSkull(Level &level, int_t x, int_t y, int_t z, int_t type);

public:
	explicit SkullTile(int_t id);

	Shape getRenderShape() override { return SHAPE_INVISIBLE; }
	bool isSolidRender() override { return false; }
	bool isCubeShaped() override { return false; }
	using Tile::getTexture;
	int_t getTexture(Facing face, int_t data) override;
	void updateShape(LevelSource &level, int_t x, int_t y, int_t z) override;
	AABB *getAABB(Level &level, int_t x, int_t y, int_t z) override;
	void onPlace(Level &level, int_t x, int_t y, int_t z) override;
	void onRemove(Level &level, int_t x, int_t y, int_t z) override;
	void playerWillDestroy(Level &level, int_t x, int_t y, int_t z, int_t data, Player &player) override;
	int_t getResource(int_t data, Random &random) override;
	void spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus) override;

	void checkWitherSpawn(Level &level, int_t x, int_t y, int_t z, SkullTileEntity &skull);
};
