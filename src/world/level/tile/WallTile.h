#pragma once

#include "world/level/tile/Tile.h"

// 1.5.2 WallBlock: cobblestone wall, data 1 is mossy
class WallTile : public Tile
{
private:
	Tile &baseTile;

public:
	WallTile(int_t id, Tile &baseTile);

	int_t getTexture(Facing face, int_t data) override;
	Shape getRenderShape() override { return SHAPE_WALL; }
	bool isCubeShaped() override { return false; }
	bool isSolidRender() override { return false; }
	bool isPathfindable(LevelSource &level, int_t x, int_t y, int_t z) override;
	void updateShape(LevelSource &level, int_t x, int_t y, int_t z) override;
	AABB *getAABB(Level &level, int_t x, int_t y, int_t z) override;
	bool connectsTo(LevelSource &level, int_t x, int_t y, int_t z);
	int_t getSpawnResourcesAuxValue(int_t data) override { return data; }
	bool shouldRenderFace(LevelSource &level, int_t x, int_t y, int_t z, Facing face) override;
	jstring getDescriptionIdForData(int_t data) override;
};
