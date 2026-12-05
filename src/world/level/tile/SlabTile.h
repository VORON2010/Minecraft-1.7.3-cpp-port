#pragma once

#include "world/level/tile/Tile.h"

// 1.5.2 SlabBlock + StoneSlabBlock: data & 7 is the kind, data & 8 puts a single slab in the top half
class SlabTile : public Tile
{
protected:
	bool fullBlock = false;

public:
	// highest data value a stone slab can have (1.4.7: 6 nether brick)
	static constexpr int_t MAX_STONE_DATA = 6;
	static constexpr int_t TOP_SLOT_BIT = 8;

	SlabTile(int_t id, bool fullBlock);
	SlabTile(int_t id, bool fullBlock, const Material &material);

	static bool isSingleSlab(int_t id);

	int_t getTexture(Facing face, int_t data) override;
	int_t getTexture(Facing face) override { return getTexture(face, 0); }
	bool isCubeShaped() override;
	bool isSolidRender() override;
	bool shouldRenderFace(LevelSource &level, int_t x, int_t y, int_t z, Facing face) override;
	void updateShape(LevelSource &level, int_t x, int_t y, int_t z) override;
	void addAABBs(Level &level, int_t x, int_t y, int_t z, AABB &bb, std::vector<AABB *> &aabbList) override;
	int_t getPlacementData(Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ, int_t data) override;
	int_t getResourceCount(Random &random) override;
	int_t getResource(int_t data, Random &random) override;
	int_t getSpawnResourcesAuxValue(int_t data) override;
	jstring getDescriptionIdForData(int_t data) override;
	bool hasSolidTop(int_t data) override { return fullBlock || (data & TOP_SLOT_BIT) != 0; }

	// the single and double slab of this kind
	virtual int_t singleId() const;
	virtual int_t doubleId() const;

	void updateDefaultShape() override;
};

// 1.5.2 WoodenSlabBlock: oak, spruce, birch, jungle
class WoodSlabTile : public SlabTile
{
public:
	WoodSlabTile(int_t id, bool fullBlock);

	int_t getTexture(Facing face, int_t data) override;
	jstring getDescriptionIdForData(int_t data) override;
	int_t singleId() const override;
	int_t doubleId() const override;
};
