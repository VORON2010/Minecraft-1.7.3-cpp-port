#pragma once

#include "world/item/ItemInstance.h"

class CraftingContainer;

// 1.5.2 FireworksRecipe: rocket, star and star fade
namespace FireworksRecipe
{
	bool matches(const CraftingContainer &container, ItemInstance &result);
}
