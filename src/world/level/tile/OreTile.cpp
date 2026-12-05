#include "world/level/tile/OreTile.h"
#include "world/item/Item.h"
#include "world/item/Items.h"
#include "world/level/tile/Tile.h"
#include "world/level/Level.h"
#include "util/Mth.h"

OreTile::OreTile(int_t id, int_t tex) : Tile(id, tex, Material::stone)
{
}

int_t OreTile::getResource(int_t data, Random &random)
{
	if (id == Tile::coalOre.id)
		return Items::coal->getShiftedIndex();
	if (id == Tile::diamondOre.id)
		return Items::diamond->getShiftedIndex();
	if (id == Tile::lapisOre.id)
		return Items::dyePowder->getShiftedIndex();
	if (id == Tile::emeraldOre.id)
		return Items::emerald->getShiftedIndex();
	return id; 
}

int_t OreTile::getResourceCount(Random &random)
{
	if (id == Tile::lapisOre.id)
		return 4 + random.nextInt(5);
	return 1;
}

int_t OreTile::getSpawnResourcesAuxValue(int_t data)
{
	if (id == Tile::lapisOre.id)
		return 4; 
	return 0;
}
int_t OreTile::getResourceCountForLootBonus(int_t bonus, Random &random)
{
	if (bonus > 0 && id != getResource(0, random))
	{
		int_t extra = random.nextInt(bonus + 2) - 1;
		if (extra < 0)
			extra = 0;
		return getResourceCount(random) * (extra + 1);
	}
	return getResourceCount(random);
}

void OreTile::spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus)
{
	Tile::spawnResourcesBonus(level, x, y, z, data, chance, bonus);
	if (getResource(data, level.random) == id)
		return;
	int_t xp = 0;
	if (id == Tile::coalOre.id)
		xp = Mth::nextInt(level.random, 0, 2);
	else if (id == Tile::diamondOre.id)
		xp = Mth::nextInt(level.random, 3, 7);
	else if (id == Tile::emeraldOre.id)
		xp = Mth::nextInt(level.random, 3, 7);
	else if (id == Tile::lapisOre.id)
		xp = Mth::nextInt(level.random, 2, 5);
	popExperience(level, x, y, z, xp);
}
