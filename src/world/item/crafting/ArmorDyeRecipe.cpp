#include "world/item/crafting/ArmorDyeRecipe.h"

#include <algorithm>

#include "world/entity/animal/Sheep.h"
#include "world/item/ItemArmor.h"
#include "world/item/Items.h"
#include "world/item/crafting/CraftingContainer.h"

namespace ArmorDyeRecipe
{

bool matches(const CraftingContainer &container, ItemInstance &result)
{
	result = ItemInstance();
	const int_t dye = Items::dyePowder->getShiftedIndex();
	ItemInstance armor;
	const ItemArmor *armorItem = nullptr;
	int_t dyes = 0;
	for (int_t y = 0; y < 3; ++y)
		for (int_t x = 0; x < 3; ++x)
		{
			ItemInstance stack = container.getItem(x, y);
			if (stack.isEmpty())
				continue;
			if (auto *candidate = dynamic_cast<ItemArmor *>(stack.getItem()))
			{
				if (candidate->renderIndex != 0 || armorItem != nullptr)
					return false;
				armorItem = candidate;
				armor = stack;
			}
			else if (stack.itemID == dye)
				++dyes;
			else
				return false;
		}
	if (armorItem == nullptr || dyes == 0)
		return false;

	int_t sum[3] = {0, 0, 0};
	int_t brightness = 0;
	int_t count = 0;
	ItemInstance dyed = armor;
	dyed.stackSize = 1;
	if (armorItem->hasArmorColor(armor))
	{
		int_t color = armorItem->getArmorColor(dyed);
		float r = ((color >> 16) & 255) / 255.0f;
		float g = ((color >> 8) & 255) / 255.0f;
		float b = (color & 255) / 255.0f;
		brightness = static_cast<int_t>(brightness + std::max(r, std::max(g, b)) * 255.0f);
		sum[0] = static_cast<int_t>(sum[0] + r * 255.0f);
		sum[1] = static_cast<int_t>(sum[1] + g * 255.0f);
		sum[2] = static_cast<int_t>(sum[2] + b * 255.0f);
		++count;
	}
	for (int_t y = 0; y < 3; ++y)
		for (int_t x = 0; x < 3; ++x)
		{
			ItemInstance stack = container.getItem(x, y);
			if (stack.isEmpty() || stack.itemID != dye)
				continue;
			const float *wool = Sheep::COLORS[~stack.itemDamage & 15];
			int_t r = static_cast<int_t>(wool[0] * 255.0f);
			int_t g = static_cast<int_t>(wool[1] * 255.0f);
			int_t b = static_cast<int_t>(wool[2] * 255.0f);
			brightness += std::max(r, std::max(g, b));
			sum[0] += r;
			sum[1] += g;
			sum[2] += b;
			++count;
		}
	int_t r = sum[0] / count;
	int_t g = sum[1] / count;
	int_t b = sum[2] / count;
	float average = static_cast<float>(brightness) / static_cast<float>(count);
	float top = static_cast<float>(std::max(r, std::max(g, b)));
	r = static_cast<int_t>(r * average / top);
	g = static_cast<int_t>(g * average / top);
	b = static_cast<int_t>(b * average / top);
	armorItem->setArmorColor(dyed, (r << 16) + (g << 8) + b);
	result = dyed;
	return true;
}

}
