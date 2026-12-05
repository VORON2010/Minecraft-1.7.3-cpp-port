#include "client/gui/ContainerScreen.h"
#include "world/item/enchantment/Enchantment.h"

#include "client/Minecraft.h"
#include "client/Options.h"
#include "client/locale/Language.h"
#include "world/entity/player/Player.h"
#include "world/item/Item.h"
#include "world/item/Items.h"
#include "world/item/ItemDye.h"
#include "world/item/ItemInstance.h"
#include "world/level/tile/ClothTile.h"
#include "world/level/tile/Tile.h"

ContainerScreen::ContainerScreen(Minecraft &minecraft) : Screen(minecraft)
{
}

bool ContainerScreen::shouldClose(bool alive, bool removed)
{
	return !alive || removed;
}


jstring ContainerScreen::getTooltipName(const ItemInstance &stack)
{
	if (!stack.customName.empty())
		return u"\u00a7o" + stack.customName;
	jstring key;
	Item *item = stack.getItem();
	if (item != nullptr)
	{
		jstring custom = item->getHoverName(stack);
		if (!custom.empty())
			return custom;
		key = item->getDescriptionId(stack);
	}
	else if (stack.itemID > 0 && stack.itemID < static_cast<int_t>(Tile::tiles.size()) && Tile::tiles[stack.itemID] != nullptr)
	{
		
		key = Tile::tiles[stack.itemID]->getDescriptionIdForData(stack.itemDamage);
		if (stack.itemID == 145)
		{
			static const char16_t *const anvilNames[] = {u".intact", u".slightlyDamaged", u".veryDamaged"};
			int_t d = stack.itemDamage;
			key += anvilNames[d >= 0 && d < 3 ? d : 0];
		}
		if (stack.itemID == Tile::wool.id)
			key += u"." + ItemDye::getDyeColorName(~stack.itemDamage & 15);
	}

	jstring name = Language::getInstance().getElementName(key);
	size_t start = 0;
	while (start < name.size() && static_cast<uchar_t>(name[start]) <= u' ')
		start++;
	size_t end = name.size();
	while (end > start && static_cast<uchar_t>(name[end - 1]) <= u' ')
		end--;
	return name.substr(start, end - start);
}

// 1.5.2 ItemStack.getTooltip plus the colouring from InventoryMenuScreen.renderTooltip
std::vector<jstring> ContainerScreen::getTooltipLines(const ItemInstance &stack, const Options *options)
{
	std::vector<jstring> lines;
	Item *item = stack.getItem();
	bool advanced = options != nullptr && options->advancedItemTooltips;
	bool customName = !stack.customName.empty();
	jstring name = customName ? stack.customName : getTooltipName(stack);
	if (customName)
		name = u"\u00a7o" + name + u"\u00a7r";
	if (advanced)
	{
		jstring close;
		if (!name.empty())
		{
			name += u" (";
			close = u")";
		}
		jstring id = String::toString(stack.itemID);
		while (id.size() < 4)
			id = u"0" + id;
		if (stack.getHasSubtypes())
			name += u"#" + id + u"/" + String::toString(stack.itemDamage) + close;
		else
			name += u"#" + id + close;
	}
	else if (!customName && Items::map != nullptr && stack.itemID == Items::map->getShiftedIndex())
		name += u" #" + String::toString(stack.itemDamage);
	lines.push_back(name);
	if (item != nullptr)
		item->appendHoverText(stack, lines);
	for (const auto &e : stack.enchantments)
		if (e.first >= 0 && e.first < 256 && Enchantment::enchantments[e.first] != nullptr)
			lines.push_back(Enchantment::enchantments[e.first]->getFullname(e.second));
	if (stack.displayColor >= 0)
	{
		if (advanced)
		{
			static const char16_t digits[] = u"0123456789ABCDEF";
			jstring hexColor;
			for (int_t value = stack.displayColor; value > 0 || hexColor.empty(); value >>= 4)
				hexColor.insert(hexColor.begin(), digits[value & 15]);
			lines.push_back(u"Color: #" + hexColor);
		}
		else
			lines.push_back(u"\u00a7o" + Language::getInstance().getElement(u"item.dyed"));
	}
	for (const jstring &line : stack.lore)
		lines.push_back(u"\u00a75\u00a7o" + line);
	if (advanced && item != nullptr && item->getMaxDamage() > 0 && stack.itemDamage > 0)
		lines.push_back(u"Durability: " + String::toString(item->getMaxDamage() - stack.itemDamage) + u" / " + String::toString(item->getMaxDamage()));

	int_t rarity = item != nullptr ? item->getRarity(stack) : (stack.isEnchanted() ? 11 : 15);
	static const char16_t hex[] = u"0123456789abcdef";
	for (size_t i = 0; i < lines.size(); ++i)
		lines[i] = (i == 0 ? jstring(u"\u00a7") + hex[rarity & 15] : jstring(u"\u00a77")) + lines[i];
	return lines;
}

void ContainerScreen::tick()
{
	Screen::tick();
	if (minecraft.player != nullptr &&
		shouldClose(minecraft.player->isAlive(), minecraft.player->removed))
	{
		minecraft.player->closeContainer();
	}
}
