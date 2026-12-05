#include "world/level/tile/CropsTile.h"

#include "util/Mth.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"

namespace
{
	constexpr int_t FARMLAND_TILE_ID = 60;
}

CropsTile::CropsTile(int_t id, int_t tex) : FlowerTile(id, tex)
{
	setTicking(true);
	setShape(0.0f, 0.0f, 0.0f, 1.0f, 0.25f, 1.0f);
}

int_t CropsTile::getTexture(Facing face, int_t data)
{
	(void)face;
	if (data < 0 || data > 7)
		data = 7;
	return tex + data;
}

void CropsTile::tick(Level &level, int_t x, int_t y, int_t z, Random &random)
{
	FlowerTile::tick(level, x, y, z, random);
	if (level.getTile(x, y, z) != id)
		return;
	if (level.getRawBrightness(x, y + 1, z) < 9)
		return;

	int_t data = level.getData(x, y, z);
	if (data >= 7)
		return;

	float growthSpeed = getGrowthSpeed(level, x, y, z);
	if (random.nextInt(static_cast<int_t>(25.0f / growthSpeed) + 1) == 0)
		level.setData(x, y, z, data + 1);
}

void CropsTile::growFully(Level &level, int_t x, int_t y, int_t z)
{
	int_t data = level.getData(x, y, z) + Mth::nextInt(level.random, 2, 5);
	if (data > 7)
		data = 7;
	level.setData(x, y, z, data);
}

int_t CropsTile::getSeedItem() const
{
	return Items::seeds->getShiftedIndex();
}

int_t CropsTile::getPlantItem() const
{
	return Items::wheat->getShiftedIndex();
}

int_t CropsTile::getResource(int_t data, Random &random)
{
	(void)random;
	return data == 7 ? getPlantItem() : getSeedItem();
}

void CropsTile::spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus)
{
	Tile::spawnResourcesBonus(level, x, y, z, data, chance, 0);
	if (level.isOnline)
		return;
	if (data >= 7)
	{
		int_t count = 3 + bonus;
		for (int_t i = 0; i < count; ++i)
		{
			if (level.random.nextInt(15) <= data)
				popResource(level, x, y, z, ItemInstance(getSeedItem(), 1, 0));
		}
	}
}

bool CropsTile::canSurviveOn(int_t belowTile) const
{
	return belowTile == FARMLAND_TILE_ID;
}

float CropsTile::getGrowthSpeed(Level &level, int_t x, int_t y, int_t z)
{
	float growthSpeed = 1.0f;
	int_t north = level.getTile(x, y, z - 1);
	int_t south = level.getTile(x, y, z + 1);
	int_t west = level.getTile(x - 1, y, z);
	int_t east = level.getTile(x + 1, y, z);
	int_t northWest = level.getTile(x - 1, y, z - 1);
	int_t northEast = level.getTile(x + 1, y, z - 1);
	int_t southEast = level.getTile(x + 1, y, z + 1);
	int_t southWest = level.getTile(x - 1, y, z + 1);
	bool adjacentX = west == id || east == id;
	bool adjacentZ = north == id || south == id;
	bool adjacentDiagonal = northWest == id || northEast == id || southEast == id || southWest == id;

	for (int_t xx = x - 1; xx <= x + 1; ++xx)
	{
		for (int_t zz = z - 1; zz <= z + 1; ++zz)
		{
			int_t belowTile = level.getTile(xx, y - 1, zz);
			float contribution = 0.0f;
			if (belowTile == FARMLAND_TILE_ID)
			{
				contribution = 1.0f;
				if (level.getData(xx, y - 1, zz) > 0)
					contribution = 3.0f;
			}
			if (xx != x || zz != z)
				contribution /= 4.0f;
			growthSpeed += contribution;
		}
	}

	if (adjacentDiagonal || (adjacentX && adjacentZ))
		growthSpeed /= 2.0f;
	return growthSpeed;
}

// carrots_0..3 sit in 200-203 (1.4.7 layout)
int_t CarrotTile::getTexture(Facing face, int_t data)
{
	(void)face;
	if (data < 7)
	{
		if (data == 6)
			data = 5;
		return tex + (data >> 1);
	}
	return tex + 3;
}

int_t CarrotTile::getSeedItem() const
{
	return Items::carrot->getShiftedIndex();
}

int_t CarrotTile::getPlantItem() const
{
	return Items::carrot->getShiftedIndex();
}

// the first three stages look like carrots, potatoes_3 is in 204
int_t PotatoTile::getTexture(Facing face, int_t data)
{
	(void)face;
	if (data < 7)
	{
		if (data == 6)
			data = 5;
		return tex + (data >> 1);
	}
	return tex + 4;
}

int_t PotatoTile::getSeedItem() const
{
	return Items::potato->getShiftedIndex();
}

int_t PotatoTile::getPlantItem() const
{
	return Items::potato->getShiftedIndex();
}

void PotatoTile::spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus)
{
	CropsTile::spawnResourcesBonus(level, x, y, z, data, chance, bonus);
	if (level.isOnline)
		return;
	if (data >= 7 && level.random.nextInt(50) == 0)
		popResource(level, x, y, z, ItemInstance(Items::poisonousPotato->getShiftedIndex(), 1, 0));
}
