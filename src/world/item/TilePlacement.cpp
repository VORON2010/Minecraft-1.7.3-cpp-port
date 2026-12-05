#include "world/item/TilePlacement.h"

#include "world/entity/player/Player.h"
#include "world/item/ItemInstance.h"
#include "world/level/Level.h"
#include "world/level/tile/Tile.h"
#include "world/phys/AABB.h"
#include "world/stats/StatList.h"
#include "world/level/tile/DeadBushTile.h"
#include "world/level/tile/FireTile.h"
#include "world/level/tile/SnowTile.h"
#include "world/level/tile/TallGrassTile.h"
#include "world/level/tile/VineTile.h"

namespace TilePlacement
{

float clickX = 0.5f, clickY = 0.5f, clickZ = 0.5f;

namespace
{
	bool isReplaceable(Level &level, int_t x, int_t y, int_t z)
	{
		int_t existingId = level.getTile(x, y, z);
		if (existingId == 0 || existingId == Tile::snow.id || existingId == Tile::vine.id || existingId == Tile::tallGrass.id || existingId == Tile::deadBush.id || existingId == Tile::fire.id)
			return true;
		Tile *existingTile = Tile::tiles[existingId];
		return existingTile != nullptr && existingTile->material.isLiquid();
	}
}

void offset(int_t &x, int_t &y, int_t &z, Facing face)
{
	switch (face)
	{
	case Facing::DOWN: y--; break;
	case Facing::UP: y++; break;
	case Facing::NORTH: z--; break;
	case Facing::SOUTH: z++; break;
	case Facing::WEST: x--; break;
	case Facing::EAST: x++; break;
	default: break;
	}
}

bool place(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face, int_t tileId, int_t data)
{
	Tile *tile = tileId > 0 && tileId < static_cast<int_t>(Tile::tiles.size()) ? Tile::tiles[tileId] : nullptr;
	if (tile == nullptr || stack.isEmpty())
		return false;

	int_t clicked = level.getTile(x, y, z);
	if (clicked == Tile::snow.id)
		face = Facing::UP;
	else if (clicked != Tile::vine.id && clicked != Tile::tallGrass.id && clicked != Tile::deadBush.id)
		offset(x, y, z, face);

	if (y < 0 || y >= Level::DEPTH)
		return false;
	if (!isReplaceable(level, x, y, z) || !tile->mayPlaceOnFace(level, x, y, z, face))
		return false;
	AABB *box = tile->getAABB(level, x, y, z);
	if (box != nullptr && !level.isUnobstructed(*box))
		return false;

	int_t placed = tile->getPlacementData(level, x, y, z, face, clickX, clickY, clickZ, tile->getPlacedData(data));
	if (!level.setTileAndData(x, y, z, tileId, placed))
		return false;
	if (level.getTile(x, y, z) == tileId)
	{
		tile->setPlacedOnFace(level, x, y, z, face);
		tile->setPlacedBy(level, x, y, z, player);
	}
	if (tile->soundType != nullptr)
	{
		StepSound *ss = tile->soundType;
		level.playSoundEffect(x + 0.5, y + 0.5, z + 0.5, ss->getPlaceSound(), (ss->getVolume() + 1.0f) / 2.0f, ss->getPitch() * 0.8f);
	}
	stack.stackSize--;
	return true;
}

}
