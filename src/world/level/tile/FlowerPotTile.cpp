#include "world/level/tile/FlowerPotTile.h"

#include "world/entity/player/Player.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/level/tile/FlowerTile.h"
#include "world/level/tile/SaplingTile.h"
#include "world/level/tile/MushroomTile.h"
#include "world/level/tile/CactusTile.h"
#include "world/level/tile/DeadBushTile.h"
#include "world/level/tile/TallGrassTile.h"

FlowerPotTile::FlowerPotTile(int_t id) : Tile(id, 186, Material::circuits())
{
	updateDefaultShape();
	updateCachedProperties();
}

void FlowerPotTile::updateDefaultShape()
{
	float size = 0.375f;
	float half = size / 2.0f;
	setShape(0.5f - half, 0.0f, 0.5f - half, 0.5f + half, size, 0.5f + half);
}

bool FlowerPotTile::use(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	ItemInstance *held = player.inventory.getCurrentItem();
	if (held == nullptr || held->isEmpty())
		return false;
	if (level.getData(x, y, z) != 0)
		return false;
	int_t data = getDataFor(*held);
	if (data <= 0)
		return false;
	level.setData(x, y, z, data);
	if (!player.abilities.instabuild && --held->stackSize <= 0)
		player.inventory.setItem(player.inventory.currentItem, ItemInstance());
	return true;
}

bool FlowerPotTile::mayPlace(Level &level, int_t x, int_t y, int_t z)
{
	return Tile::mayPlace(level, x, y, z) && level.isTopSolidBlocking(x, y - 1, z);
}

void FlowerPotTile::neighborChanged(Level &level, int_t x, int_t y, int_t z, int_t tile)
{
	(void)tile;
	if (!level.isTopSolidBlocking(x, y - 1, z))
	{
		spawnResources(level, x, y, z, level.getData(x, y, z));
		level.setTile(x, y, z, 0);
	}
}

void FlowerPotTile::spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus)
{
	Tile::spawnResourcesBonus(level, x, y, z, data, chance, bonus);
	if (data > 0)
	{
		ItemInstance plant = getPlant(data);
		if (!plant.isEmpty())
			popResource(level, x, y, z, plant);
	}
}

int_t FlowerPotTile::getResource(int_t data, Random &random)
{
	(void)data;
	(void)random;
	return Items::flowerPot->getShiftedIndex();
}

ItemInstance FlowerPotTile::getPlant(int_t data)
{
	switch (data)
	{
	case 1: return ItemInstance(Tile::rose.id, 1, 0);
	case 2: return ItemInstance(Tile::flower.id, 1, 0);
	case 3: return ItemInstance(Tile::sapling.id, 1, 0);
	case 4: return ItemInstance(Tile::sapling.id, 1, 1);
	case 5: return ItemInstance(Tile::sapling.id, 1, 2);
	case 6: return ItemInstance(Tile::sapling.id, 1, 3);
	case 7: return ItemInstance(Tile::redMushroom.id, 1, 0);
	case 8: return ItemInstance(Tile::brownMushroom.id, 1, 0);
	case 9: return ItemInstance(Tile::cactus.id, 1, 0);
	case 10: return ItemInstance(Tile::deadBush.id, 1, 0);
	case 11: return ItemInstance(Tile::tallGrass.id, 1, 2);
	default: return ItemInstance();
	}
}

int_t FlowerPotTile::getDataFor(const ItemInstance &stack)
{
	int_t id = stack.itemID;
	if (id == Tile::rose.id)
		return 1;
	if (id == Tile::flower.id)
		return 2;
	if (id == Tile::cactus.id)
		return 9;
	if (id == Tile::brownMushroom.id)
		return 8;
	if (id == Tile::redMushroom.id)
		return 7;
	if (id == Tile::deadBush.id)
		return 10;
	if (id == Tile::sapling.id)
	{
		switch (stack.itemDamage)
		{
		case 0: return 3;
		case 1: return 4;
		case 2: return 5;
		case 3: return 6;
		}
	}
	if (id == Tile::tallGrass.id && stack.itemDamage == 2)
		return 11;
	return 0;
}
