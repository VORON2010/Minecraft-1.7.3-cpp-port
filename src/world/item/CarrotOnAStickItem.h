#pragma once

#include "world/item/Item.h"

// 1.5.2 CarrotOnAStickItem: steers a saddled pig (the pig side lives in Pig)
class CarrotOnAStickItem : public Item
{
public:
	explicit CarrotOnAStickItem(int_t baseId);

	bool isFull3D() const override { return true; }
	bool shouldRotateAroundWhenRendering() const override { return true; }
	void use(ItemInstance &stack, Level &level, Player &player) const override;
};
