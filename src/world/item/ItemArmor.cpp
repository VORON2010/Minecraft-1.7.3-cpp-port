#include "world/item/ItemArmor.h"
#include "world/item/Items.h"
#include "world/item/ItemInstance.h"

const int_t ItemArmor::damageReduceAmountArray[] = {3, 8, 6, 3};
const int_t ItemArmor::maxDamageArray[] = {11, 16, 15, 13};

namespace
{
	// 1.5.2 ArmorItem.Tier by render index: cloth, chain, iron, diamond, gold
	const int_t TIER_DURABILITY[5] = {5, 15, 15, 33, 7};
	const int_t TIER_PROTECTION[5][4] = {{1, 3, 2, 1}, {2, 5, 4, 1}, {2, 6, 5, 2}, {3, 8, 6, 3}, {2, 5, 3, 1}};
}

ItemArmor::ItemArmor(int_t id, int_t armorLevel, int_t renderIndex, int_t armorType)
	: Item(id), armorLevel(armorLevel), armorType(armorType), damageReduceAmount(TIER_PROTECTION[renderIndex][armorType]),
	  renderIndex(renderIndex)
{
	setMaxStackSize(1);
	setMaxDamage(maxDamageArray[armorType] * TIER_DURABILITY[renderIndex]);
}

// 1.5.2 ArmorItem: leather can be dyed, the second icon layer stays untinted
int_t ItemArmor::getLayerColor(const ItemInstance &stack, int_t layer) const
{
	if (layer > 0)
		return 0xFFFFFF;
	int_t color = getArmorColor(stack);
	return color < 0 ? 0xFFFFFF : color;
}

int_t ItemArmor::getLayerIcon(const ItemInstance &stack, int_t layer) const
{
	return layer == 1 ? getIcon(stack) + 144 : getIcon(stack);
}

bool ItemArmor::hasArmorColor(const ItemInstance &stack) const
{
	return renderIndex == 0 && stack.displayColor >= 0;
}

int_t ItemArmor::getArmorColor(const ItemInstance &stack) const
{
	if (renderIndex != 0)
		return -1;
	return stack.displayColor >= 0 ? stack.displayColor : 10511680;
}

void ItemArmor::removeArmorColor(ItemInstance &stack) const
{
	if (renderIndex == 0)
		stack.displayColor = -1;
}

void ItemArmor::setArmorColor(ItemInstance &stack, int_t color) const
{
	if (renderIndex == 0)
		stack.displayColor = color;
}
bool ItemArmor::isValidRepairItem(const ItemInstance &stack, const ItemInstance &material) const
{
	// 1.4.7 ArmorItem.Tier.getRepairIngredient: leather, iron (chain too), iron, diamond, gold
	(void)stack;
	int_t wanted = 0;
	switch (renderIndex)
	{
	case 0: wanted = Items::leather->getShiftedIndex(); break;
	case 1: wanted = Items::ingotIron->getShiftedIndex(); break;
	case 2: wanted = Items::ingotIron->getShiftedIndex(); break;
	case 3: wanted = Items::diamond->getShiftedIndex(); break;
	case 4: wanted = Items::ingotGold->getShiftedIndex(); break;
	}
	return material.itemID == wanted;
}
