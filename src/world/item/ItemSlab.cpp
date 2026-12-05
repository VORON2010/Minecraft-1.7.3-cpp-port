#include "world/item/ItemSlab.h"

#include "world/item/ItemInstance.h"
#include "world/item/TilePlacement.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"
#include "world/level/tile/SlabTile.h"
#include "world/level/tile/Tile.h"
#include "world/phys/AABB.h"

ItemSlab::ItemSlab(int_t baseId, SlabTile &singleSlab, SlabTile &doubleSlab)
	: Item(baseId), singleSlab(singleSlab), doubleSlab(doubleSlab)
{
	setMaxDamage(0);
	setHasSubtypes(true);
}

int_t ItemSlab::getIcon(const ItemInstance &stack) const
{
	return singleSlab.getTexture(Facing::NORTH, stack.itemDamage);
}

jstring ItemSlab::getDescriptionId(const ItemInstance &stack) const
{
	return singleSlab.getDescriptionIdForData(stack.itemDamage);
}

bool ItemSlab::placeDouble(ItemInstance &stack, Level &level, int_t x, int_t y, int_t z, int_t kind) const
{
	AABB *box = doubleSlab.getAABB(level, x, y, z);
	if ((box == nullptr || level.isUnobstructed(*box)) && level.setTileAndData(x, y, z, doubleSlab.id, kind))
	{
		if (StepSound *ss = doubleSlab.soundType)
			level.playSoundEffect(x + 0.5f, y + 0.5f, z + 0.5f, ss->getPlaceSound(), (ss->getVolume() + 1.0f) / 2.0f, ss->getPitch() * 0.8f);
		stack.stackSize--;
	}
	return true;
}

bool ItemSlab::useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const
{
	return useOnHit(stack, player, level, x, y, z, face, 0.5f, 0.5f, 0.5f);
}

bool ItemSlab::useOnHit(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ) const
{
	if (stack.stackSize <= 0)
		return false;
	int_t tile = level.getTile(x, y, z);
	int_t data = level.getData(x, y, z);
	int_t kind = data & 7;
	bool top = (data & 8) != 0;
	if (((face == Facing::UP && !top) || (face == Facing::DOWN && top)) && tile == singleSlab.id && kind == stack.itemDamage)
		return placeDouble(stack, level, x, y, z, kind);
	if (combineSlabs(stack, level, x, y, z, face))
		return true;
	float oldX = TilePlacement::clickX, oldY = TilePlacement::clickY, oldZ = TilePlacement::clickZ;
	TilePlacement::clickX = clickX;
	TilePlacement::clickY = clickY;
	TilePlacement::clickZ = clickZ;
	bool placed = TilePlacement::place(stack, player, level, x, y, z, face, singleSlab.id, stack.itemDamage);
	TilePlacement::clickX = oldX;
	TilePlacement::clickY = oldY;
	TilePlacement::clickZ = oldZ;
	return placed;
}

bool ItemSlab::combineSlabs(ItemInstance &stack, Level &level, int_t x, int_t y, int_t z, Facing face) const
{
	TilePlacement::offset(x, y, z, face);
	int_t tile = level.getTile(x, y, z);
	int_t kind = level.getData(x, y, z) & 7;
	if (tile == singleSlab.id && kind == stack.itemDamage)
		return placeDouble(stack, level, x, y, z, kind);
	return false;
}
