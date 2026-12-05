#pragma once

#include "world/item/ItemFood.h"

// 1.5.2 SeedFoodItem: carrot and potato, food that is also planted on farmland
class ItemSeedFood : public ItemFood
{
private:
	int_t cropTileId = 0;
	int_t soilTileId = 0;

public:
	ItemSeedFood(int_t baseId, int_t healAmount, float saturationModifier, int_t cropTileId, int_t soilTileId);

	bool useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const override;
};
