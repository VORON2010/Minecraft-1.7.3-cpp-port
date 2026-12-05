#pragma once

#include "world/item/Item.h"

class ItemDye : public Item
{
public:
	ItemDye(int_t baseId);

	int_t getIcon(const ItemInstance &stack) const override;
	jstring getDescriptionId(const ItemInstance &stack) const override;
	
	static const jstring &getDyeColorName(int_t colour);
	void saddleEntity(ItemInstance &stack, Mob &target) const override;
	// 1.4.7 DyeItem.useOn: bone meal grows plants, cocoa beans go on jungle logs
	bool useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const override;
};