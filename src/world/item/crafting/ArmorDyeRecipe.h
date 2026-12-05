#pragma once

#include "world/item/ItemInstance.h"

class CraftingContainer;

// 1.5.2 DyeArmorRecipe: leather armour plus dyes, colours mixed by brightness
namespace ArmorDyeRecipe
{
	bool matches(const CraftingContainer &container, ItemInstance &result);
}
