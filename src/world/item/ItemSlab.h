#pragma once

#include "world/item/Item.h"

class SlabTile;

// 1.5.2 SlabBlockItem: puts a single slab, or makes a double one out of two
class ItemSlab : public Item
{
private:
	SlabTile &singleSlab;
	SlabTile &doubleSlab;

	bool combineSlabs(ItemInstance &stack, Level &level, int_t x, int_t y, int_t z, Facing face) const;
	bool placeDouble(ItemInstance &stack, Level &level, int_t x, int_t y, int_t z, int_t kind) const;

public:
	ItemSlab(int_t baseId, SlabTile &singleSlab, SlabTile &doubleSlab);

	int_t getIcon(const ItemInstance &stack) const override;
	jstring getDescriptionId(const ItemInstance &stack) const override;
	bool useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const override;
	bool useOnHit(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face, float clickX, float clickY, float clickZ) const override;
};
