#pragma once

#include "world/level/tile/FlowerTile.h"

// 1.5.2 WheatBlock: wheat, and the base of carrots and potatoes
class CropsTile : public FlowerTile
{
public:
	CropsTile(int_t id, int_t tex);

	int_t getTexture(Facing face, int_t data) override;
	Shape getRenderShape() override { return SHAPE_ROWS; }
	void tick(Level &level, int_t x, int_t y, int_t z, Random &random) override;
	int_t getResource(int_t data, Random &random) override;
	int_t getResourceCount(Random &random) override { (void)random; return 1; }
	void spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus) override;

	// bone meal
	void growFully(Level &level, int_t x, int_t y, int_t z);

	virtual int_t getSeedItem() const;
	virtual int_t getPlantItem() const;

protected:
	bool canSurviveOn(int_t belowTile) const override;

private:
	float getGrowthSpeed(Level &level, int_t x, int_t y, int_t z);
};

// 1.5.2 CarrotsBlock
class CarrotTile : public CropsTile
{
public:
	explicit CarrotTile(int_t id) : CropsTile(id, 200) {}

	int_t getTexture(Facing face, int_t data) override;
	int_t getSeedItem() const override;
	int_t getPlantItem() const override;
};

// 1.5.2 PotatoesBlock: sometimes a poisonous potato too
class PotatoTile : public CropsTile
{
public:
	explicit PotatoTile(int_t id) : CropsTile(id, 200) {}

	int_t getTexture(Facing face, int_t data) override;
	int_t getSeedItem() const override;
	int_t getPlantItem() const override;
	void spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus) override;
};
