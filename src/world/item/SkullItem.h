#pragma once

#include "world/item/Item.h"

// 1.5.2 SkullItem
class SkullItem : public Item
{
public:
	static const char16_t *const SKULL_TYPES[5];

	explicit SkullItem(int_t baseId);

	bool useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const override;
	int_t getIcon(const ItemInstance &stack) const override;
	jstring getDescriptionId(const ItemInstance &stack) const override;
	jstring getHoverName(const ItemInstance &stack) const override;
};
