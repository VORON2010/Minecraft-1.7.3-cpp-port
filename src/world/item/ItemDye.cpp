#include "world/item/ItemDye.h"

#include "world/entity/animal/Sheep.h"
#include "world/item/ItemInstance.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"
#include "world/level/levelgen/feature/HugeMushroomFeature.h"
#include "world/level/tile/CocoaTile.h"
#include "world/level/tile/CropsTile.h"
#include "world/level/tile/SaplingTile.h"
#include "world/level/tile/StemTile.h"
#include "world/level/tile/TallGrassTile.h"
#include "world/level/tile/Tile.h"
#include "world/level/tile/GrassTile.h"
#include "world/level/tile/TreeTile.h"
#include "world/level/tile/MushroomTile.h"

namespace
{
	const jstring dyeColors[] = {
		u"black", u"red", u"green", u"brown",
		u"blue", u"purple", u"cyan", u"silver",
		u"gray", u"pink", u"lime", u"yellow",
		u"lightBlue", u"magenta", u"orange", u"white"
	};
}

ItemDye::ItemDye(int_t baseId) : Item(baseId)
{
	setHasSubtypes(true);
	setMaxDamage(0);
	setMaxStackSize(64);
}

int_t ItemDye::getIcon(const ItemInstance &stack) const
{
	return iconIndex + (stack.itemDamage % 8) * 16 + (stack.itemDamage / 8);
}

const jstring &ItemDye::getDyeColorName(int_t colour)
{
	return dyeColors[colour & 15];
}

jstring ItemDye::getDescriptionId(const ItemInstance &stack) const
{
	int_t dye = stack.itemDamage & 15;
	return u"item.dyePowder." + dyeColors[dye];
}

void ItemDye::saddleEntity(ItemInstance &stack, Mob &target) const
{
	Sheep *sheep = dynamic_cast<Sheep *>(&target);
	if (sheep != nullptr)
	{
		int_t color = ~stack.itemDamage & 15;
		if (!sheep->isSheared() && sheep->getFleeceColor() != color)
		{
			sheep->setFleeceColor(color);
			stack.stackSize--;
		}
	}
}
bool ItemDye::useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const
{
	(void)player;
	if (stack.itemDamage == 15)
	{
		int_t tile = level.getTile(x, y, z);
		if (tile == Tile::sapling.id)
		{
			if (!level.isOnline)
			{
				Tile::sapling.growTree(level, x, y, z, level.random);
				stack.stackSize--;
			}
			return true;
		}
		if (tile == Tile::brownMushroom.id || tile == Tile::redMushroom.id)
		{
			if (!level.isOnline)
			{
				int_t data = level.getData(x, y, z);
				level.setTileNoUpdate(x, y, z, 0);
				HugeMushroomFeature feature(tile == Tile::brownMushroom.id ? 0 : 1);
				if (feature.place(level, level.random, x, y, z))
					stack.stackSize--;
				else
					level.setTileAndDataNoUpdate(x, y, z, tile, data);
			}
			return true;
		}
		if (tile == Tile::melonStem.id || tile == Tile::pumpkinStem.id)
		{
			if (level.getData(x, y, z) == 7)
				return false;
			if (!level.isOnline)
			{
				static_cast<StemTile *>(Tile::tiles[tile])->growFully(level, x, y, z);
				stack.stackSize--;
			}
			return true;
		}
		if (tile == Tile::crops.id || tile == Tile::carrots.id || tile == Tile::potatoes.id)
		{
			if (level.getData(x, y, z) == 7)
				return false;
			if (!level.isOnline)
			{
				static_cast<CropsTile *>(Tile::tiles[tile])->growFully(level, x, y, z);
				stack.stackSize--;
			}
			return true;
		}
		if (tile == Tile::cocoa.id)
		{
			if (!level.isOnline)
			{
				level.setData(x, y, z, 8 | (level.getData(x, y, z) & 3));
				stack.stackSize--;
			}
			return true;
		}
		if (tile == Tile::grass.id)
		{
			if (!level.isOnline)
			{
				stack.stackSize--;
				Random &random = itemRandom;
				for (int_t i = 0; i < 128; ++i)
				{
					int_t gx = x, gy = y + 1, gz = z;
					bool blocked = false;
					for (int_t j = 0; j < i / 16; ++j)
					{
						gx += random.nextInt(3) - 1;
						gy += (random.nextInt(3) - 1) * random.nextInt(3) / 2;
						gz += random.nextInt(3) - 1;
						if (level.getTile(gx, gy - 1, gz) != Tile::grass.id || level.isBlockNormalCube(gx, gy, gz))
						{
							blocked = true;
							break;
						}
					}
					if (blocked || level.getTile(gx, gy, gz) != 0)
						continue;
					if (random.nextInt(10) != 0)
					{
						if (Tile::tallGrass.canStay(level, gx, gy, gz))
							level.setTileAndData(gx, gy, gz, Tile::tallGrass.id, 1);
					}
					else if (random.nextInt(3) != 0)
					{
						if (Tile::flower.canStay(level, gx, gy, gz))
							level.setTile(gx, gy, gz, Tile::flower.id);
					}
					else if (Tile::rose.canStay(level, gx, gy, gz))
						level.setTile(gx, gy, gz, Tile::rose.id);
				}
			}
			return true;
		}
		return false;
	}

	if (stack.itemDamage == 3)
	{
		if (level.getTile(x, y, z) != Tile::treeTrunk.id || (level.getData(x, y, z) & 3) != 3)
			return false;
		switch (face)
		{
		case Facing::NORTH: z--; break;
		case Facing::SOUTH: z++; break;
		case Facing::WEST: x--; break;
		case Facing::EAST: x++; break;
		default: return false;
		}
		if (level.isEmptyTile(x, y, z))
		{
			int_t data = Tile::cocoa.getPlacementData(level, x, y, z, face, 0.0f, 0.0f, 0.0f, 0);
			level.setTileAndData(x, y, z, Tile::cocoa.id, data);
			if (!player.abilities.instabuild)
				stack.stackSize--;
		}
		return true;
	}
	return false;
}
