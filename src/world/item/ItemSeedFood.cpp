#include "world/item/ItemSeedFood.h"

#include "world/item/ItemInstance.h"
#include "world/level/Level.h"

ItemSeedFood::ItemSeedFood(int_t baseId, int_t healAmount, float saturationModifier, int_t cropTileId, int_t soilTileId)
	: ItemFood(baseId, healAmount, saturationModifier, false), cropTileId(cropTileId), soilTileId(soilTileId)
{
}

bool ItemSeedFood::useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const
{
	(void)player;
	if (face != Facing::UP)
		return false;
	if (level.getTile(x, y, z) != soilTileId || !level.isEmptyTile(x, y + 1, z))
		return false;
	level.setTile(x, y + 1, z, cropTileId);
	stack.stackSize--;
	return true;
}
