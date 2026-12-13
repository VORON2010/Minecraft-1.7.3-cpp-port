#include "world/item/SkullItem.h"

#include "client/locale/Language.h"
#include "nbt/CompoundTag.h"
#include "util/Mth.h"
#include "world/entity/player/Player.h"
#include "world/item/ItemInstance.h"
#include "world/level/Level.h"
#include "world/level/material/Material.h"
#include "world/level/tile/SkullTile.h"
#include "world/level/tile/entity/SkullTileEntity.h"

const char16_t *const SkullItem::SKULL_TYPES[5] = {u"skeleton", u"wither", u"zombie", u"char", u"creeper"};

SkullItem::SkullItem(int_t baseId) : Item(baseId)
{
	setMaxDamage(0);
	setHasSubtypes(true);
}

bool SkullItem::useOn(ItemInstance &stack, Player &player, Level &level, int_t x, int_t y, int_t z, Facing face) const
{
	int_t side = static_cast<int_t>(face);
	if (side == 0)
		return false;
	if (!level.getMaterial(x, y, z).isSolid())
		return false;
	if (side == 1) ++y;
	if (side == 2) --z;
	if (side == 3) ++z;
	if (side == 4) --x;
	if (side == 5) ++x;
	if (!Tile::skull.mayPlace(level, x, y, z))
		return false;

	if (!level.setTileAndData(x, y, z, Tile::skull.id, side))
		return false;
	// звук постановки, как у обычных блоков
	if (StepSound *ss = Tile::skull.soundType)
		level.playSoundEffect(x + 0.5f, y + 0.5f, z + 0.5f, ss->getPlaceSound(), (ss->getVolume() + 1.0f) / 2.0f, ss->getPitch() * 0.8f);
	int_t rotation = 0;
	if (side == 1)
		rotation = Mth::floor(static_cast<double>(player.yRot * 16.0f / 360.0f) + 0.5) & 15;
	auto skull = std::dynamic_pointer_cast<SkullTileEntity>(level.getTileEntity(x, y, z));
	if (skull != nullptr)
	{
		jstring owner;
		if (stack.otherTag != nullptr && stack.otherTag->contains(u"SkullOwner"))
			owner = stack.otherTag->getString(u"SkullOwner");
		skull->setSkullType(stack.itemDamage, owner);
		skull->setRotation(rotation);
		Tile::skull.checkWitherSpawn(level, x, y, z, *skull);
	}
	--stack.stackSize;
	return true;
}

int_t SkullItem::getIcon(const ItemInstance &stack) const
{
	int_t type = stack.itemDamage;
	if (type < 0 || type >= 5)
		type = 0;
	// 1.4.7 SkullItem.SPRITES
	return 224 + type;
}

jstring SkullItem::getDescriptionId(const ItemInstance &stack) const
{
	int_t type = stack.itemDamage;
	if (type < 0 || type >= 5)
		type = 0;
	return Item::getDescriptionId(stack) + u"." + SKULL_TYPES[type];
}

jstring SkullItem::getHoverName(const ItemInstance &stack) const
{
	if (stack.itemDamage == 3 && stack.otherTag != nullptr && stack.otherTag->contains(u"SkullOwner"))
	{
		jstring text = Language::getInstance().getElement(u"item.skull.player.name");
		jstring owner = stack.otherTag->getString(u"SkullOwner");
		size_t at = text.find(u"%s");
		if (at != jstring::npos)
			text.replace(at, 2, owner);
		return text;
	}
	return u"";
}
