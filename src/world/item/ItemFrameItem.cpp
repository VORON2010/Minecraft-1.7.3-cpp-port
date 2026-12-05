#include "world/item/ItemFrameItem.h"

#include <memory>

#include "world/entity/item/ItemFrame.h"
#include "world/item/ItemInstance.h"
#include "world/level/Level.h"

bool ItemFrameItem::useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const
{
	(void)player;
	int_t side = static_cast<int_t>(face);
	if (side == 0 || side == 1)
		return false;
	int_t dir = HangingEntity::FROM_FACING[side];
	auto frame = std::make_shared<ItemFrame>(level, x, y, z, dir);
	if (frame->canSurvive())
	{
		if (!level.isOnline)
			level.addEntity(frame);
		--stack.stackSize;
	}
	return true;
}
