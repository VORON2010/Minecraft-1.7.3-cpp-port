#include "world/item/crafting/FireworksRecipe.h"

#include <memory>
#include <vector>

#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "util/Memory.h"
#include "world/item/FireworksItems.h"
#include "world/item/Item.h"
#include "world/item/Items.h"
#include "world/item/crafting/CraftingContainer.h"

namespace FireworksRecipe
{

bool matches(const CraftingContainer &container, ItemInstance &result)
{
	result = ItemInstance();
	std::vector<ItemInstance> items;
	for (int_t y = 0; y < 3; ++y)
		for (int_t x = 0; x < 3; ++x)
			items.push_back(container.getItem(x, y));

	const int_t gunpowder = Items::gunpowder->getShiftedIndex();
	const int_t charge = Items::fireworksCharge->getShiftedIndex();
	const int_t dye = Items::dyePowder->getShiftedIndex();
	const int_t paper = Items::paper->getShiftedIndex();
	const int_t glowstone = Items::glowstoneDust->getShiftedIndex();
	const int_t diamond = Items::diamond->getShiftedIndex();
	const int_t fireCharge = Items::fireCharge->getShiftedIndex();
	const int_t feather = Items::feather->getShiftedIndex();
	const int_t goldNugget = Items::goldNugget->getShiftedIndex();
	const int_t skull = Items::skull->getShiftedIndex();

	int_t papers = 0, powders = 0, dyes = 0, charges = 0, effects = 0, shapes = 0;
	for (const ItemInstance &stack : items)
	{
		if (stack.isEmpty())
			continue;
		int_t id = stack.itemID;
		if (id == gunpowder)
			++powders;
		else if (id == charge)
			++charges;
		else if (id == dye)
			++dyes;
		else if (id == paper)
			++papers;
		else if (id == glowstone || id == diamond)
			++effects;
		else if (id == fireCharge || id == feather || id == goldNugget || id == skull)
			++shapes;
		else
			return false;
	}
	effects += dyes + shapes;

	if (powders > 3 || papers > 1)
		return false;

	if (powders >= 1 && papers == 1 && effects == 0)
	{
		result = ItemInstance(Items::fireworks->getShiftedIndex(), 1, 0);
		if (charges > 0)
		{
			auto root = std::make_shared<CompoundTag>();
			auto fireworks = Util::make_unique<CompoundTag>();
			auto explosions = std::make_shared<ListTag>();
			for (const ItemInstance &stack : items)
				if (!stack.isEmpty() && stack.itemID == charge && stack.otherTag != nullptr && stack.otherTag->contains(u"Explosion"))
					explosions->add(stack.otherTag->getCompound(u"Explosion"));
			fireworks->put(u"Explosions", explosions);
			fireworks->putByte(u"Flight", static_cast<byte_t>(powders));
			root->putCompound(u"Fireworks", std::move(fireworks));
			result.otherTag = root;
		}
		return true;
	}

	if (powders == 1 && papers == 0 && charges == 0 && dyes > 0 && shapes <= 1)
	{
		result = ItemInstance(charge, 1, 0);
		auto root = std::make_shared<CompoundTag>();
		auto explosion = Util::make_unique<CompoundTag>();
		byte_t type = 0;
		std::vector<int_t> colors;
		for (const ItemInstance &stack : items)
		{
			if (stack.isEmpty())
				continue;
			int_t id = stack.itemID;
			if (id == dye)
				colors.push_back(FireworksChargeItem::DYE_COLORS[stack.itemDamage & 15]);
			else if (id == glowstone)
				explosion->putBoolean(u"Flicker", true);
			else if (id == diamond)
				explosion->putBoolean(u"Trail", true);
			else if (id == fireCharge)
				type = 1;
			else if (id == feather)
				type = 4;
			else if (id == goldNugget)
				type = 2;
			else if (id == skull)
				type = 3;
		}
		explosion->putIntArray(u"Colors", std::move(colors));
		explosion->putByte(u"Type", type);
		root->putCompound(u"Explosion", std::move(explosion));
		result.otherTag = root;
		return true;
	}

	if (powders == 0 && papers == 0 && charges == 1 && dyes > 0 && dyes == effects)
	{
		std::vector<int_t> fades;
		ItemInstance star;
		for (const ItemInstance &stack : items)
		{
			if (stack.isEmpty())
				continue;
			if (stack.itemID == dye)
				fades.push_back(FireworksChargeItem::DYE_COLORS[stack.itemDamage & 15]);
			else if (stack.itemID == charge)
			{
				star = stack;
				star.stackSize = 1;
			}
		}
		if (star.isEmpty() || star.otherTag == nullptr || !star.otherTag->contains(u"Explosion"))
			return false;
		// the tag is shared between copies, so rebuild it before changing
		auto oldExplosion = star.otherTag->getCompound(u"Explosion");
		auto explosion = Util::make_unique<CompoundTag>();
		for (const auto &entry : oldExplosion->getTags())
			explosion->put(entry.first, entry.second);
		explosion->putIntArray(u"FadeColors", std::move(fades));
		auto root = std::make_shared<CompoundTag>();
		for (const auto &entry : star.otherTag->getTags())
			root->put(entry.first, entry.second);
		root->putCompound(u"Explosion", std::move(explosion));
		star.otherTag = root;
		result = star;
		return true;
	}
	return false;
}

}
