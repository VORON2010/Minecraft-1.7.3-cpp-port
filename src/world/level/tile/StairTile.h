#pragma once

#include "world/level/tile/Tile.h"

// 1.5.2 StairsBlock: data & 3 facing, data & 4 upside down; corners join with neighbouring stairs
class StairTile : public Tile
{
private:
	Tile &modelTile;
	int_t modelData = 0;
	bool isCorner = false;
	int_t cornerPart = 0;

	bool isSameStair(LevelSource &level, int_t x, int_t y, int_t z, int_t data);

public:
	StairTile(int_t id, Tile &modelTile, int_t modelData = 0);

	// the two halves the item icon is drawn from
	static void setPieceShape(Tile &tile, int_t data, int_t piece);
	static bool isStair(int_t tile);

	// 1.5.2 setBaseShape / setInnerPieceShape / setOuterPieceShape
	void setBaseShape(LevelSource &level, int_t x, int_t y, int_t z);
	bool setInnerPieceShape(LevelSource &level, int_t x, int_t y, int_t z);
	bool setOuterPieceShape(LevelSource &level, int_t x, int_t y, int_t z);

	bool isCubeShaped() override;
	bool isSolidRender() override;
	Shape getRenderShape() override;
	void updateShape(LevelSource &level, int_t x, int_t y, int_t z) override;
	void addAABBs(Level &level, int_t x, int_t y, int_t z, AABB &bb, std::vector<AABB *> &aabbList) override;
	int_t getTexture(Facing face, int_t data) override;
	int_t getTexture(Facing face) override;
	float getBrightness(LevelSource &level, int_t x, int_t y, int_t z) override;
	int_t getRenderLayer() override;
	float getExplosionResistance(Entity *entity) override;
	void animateTick(Level &level, int_t x, int_t y, int_t z, Random &random) override;
	void attack(Level &level, int_t x, int_t y, int_t z, Player &player) override;
	void destroy(Level &level, int_t x, int_t y, int_t z, int_t data) override;
	void onPlace(Level &level, int_t x, int_t y, int_t z) override;
	void onRemove(Level &level, int_t x, int_t y, int_t z) override;
	void stepOn(Level &level, int_t x, int_t y, int_t z, Entity &entity) override;
	void tick(Level &level, int_t x, int_t y, int_t z, Random &random) override;
	bool use(Level &level, int_t x, int_t y, int_t z, Player &player) override;
	bool mayPlace(Level &level, int_t x, int_t y, int_t z) override;
	int_t getResourceCount(Random &random) override;
	int_t getResource(int_t data, Random &random) override;
	int_t getSpawnResourcesAuxValue(int_t data) override;
	void setPlacedBy(Level &level, int_t x, int_t y, int_t z, Player &player) override;
	int_t getPlacementData(Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ, int_t data) override;
	HitResult clip(Level &level, int_t x, int_t y, int_t z, Vec3 &from, Vec3 &to) override;
	bool hasSolidTop(int_t data) override { return (data & 4) != 0; }
	void updateDefaultShape() override;
};
