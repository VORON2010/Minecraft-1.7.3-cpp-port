#pragma once

#include "world/item/Item.h"

// 1.5.2 DecorationItem for ItemFrameEntity
class ItemFrameItem : public Item
{
public:
	explicit ItemFrameItem(int_t baseId) : Item(baseId) {}

	bool useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const override;
};
