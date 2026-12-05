#pragma once

#include "world/level/tile/Tile.h"

// 1.5.2 CocoaBlock: data & 3 facing (towards the log), data >> 2 growth stage 0..2
class CocoaTile : public Tile
{
public:
	explicit CocoaTile(int_t id);

	static int_t getFacing(int_t data) { return data & 3; }
	static int_t getAge(int_t data) { return (data & 12) >> 2; }

	void tick(Level &level, int_t x, int_t y, int_t z, Random &random) override;
	bool canSurvive(Level &level, int_t x, int_t y, int_t z);
	Shape getRenderShape() override { return SHAPE_COCOA; }
	bool isCubeShaped() override { return false; }
	bool isSolidRender() override { return false; }
	AABB *getAABB(Level &level, int_t x, int_t y, int_t z) override;
	AABB *getTileAABB(Level &level, int_t x, int_t y, int_t z) override;
	void updateShape(LevelSource &level, int_t x, int_t y, int_t z) override;
	void setPlacedBy(Level &level, int_t x, int_t y, int_t z, Player &player) override;
	int_t getPlacementData(Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ, int_t data) override;
	void neighborChanged(Level &level, int_t x, int_t y, int_t z, int_t tile) override;
	void spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus) override;
};
