#include "world/entity/item/ItemFrame.h"

#include "nbt/CompoundTag.h"
#include "util/Memory.h"
#include "world/entity/player/Player.h"
#include "world/item/Items.h"
#include "world/item/Item.h"
#include "world/level/Level.h"

ItemFrame::ItemFrame(Level &level) : HangingEntity(level)
{
}

ItemFrame::ItemFrame(Level &level, int_t x, int_t y, int_t z, int_t dir) : HangingEntity(level, x, y, z, dir)
{
	setDirection(dir);
}

bool ItemFrame::shouldRenderAtSqrDistance(double distance)
{
	double size = 16.0;
	size *= 64.0 * viewScale;
	return distance < size * size;
}

void ItemFrame::onAttack()
{
	spawnAtLocation(ItemInstance(Items::itemFrame->getShiftedIndex(), 1, 0), 0.0f);
	if (!item.isEmpty() && random.nextFloat() < dropChance)
		spawnAtLocation(item, 0.0f);
}

void ItemFrame::setItem(const ItemInstance &stack)
{
	item = stack;
	if (!item.isEmpty())
		item.stackSize = 1;
}

bool ItemFrame::interact(Player &player)
{
	if (item.isEmpty())
	{
		ItemInstance *held = player.getSelectedItem();
		if (held != nullptr && !held->isEmpty() && !level.isOnline)
		{
			setItem(*held);
			if (!player.abilities.instabuild && --held->stackSize <= 0)
				player.removeSelectedItem();
		}
	}
	else if (!level.isOnline)
		setRotation(itemRotation + 1);
	return true;
}

void ItemFrame::addAdditionalSaveData(CompoundTag &tag)
{
	if (!item.isEmpty())
	{
		auto itemTag = Util::make_shared<CompoundTag>();
		item.save(*itemTag);
		tag.put(u"Item", itemTag);
		tag.putByte(u"ItemRotation", static_cast<byte_t>(itemRotation));
		tag.putFloat(u"ItemDropChance", dropChance);
	}
	HangingEntity::addAdditionalSaveData(tag);
}

void ItemFrame::readAdditionalSaveData(CompoundTag &tag)
{
	auto itemTag = tag.getCompound(u"Item");
	if (itemTag != nullptr && !itemTag->isEmpty())
	{
		setItem(ItemInstance(*itemTag));
		setRotation(tag.getByte(u"ItemRotation"));
		if (tag.contains(u"ItemDropChance"))
			dropChance = tag.getFloat(u"ItemDropChance");
	}
	HangingEntity::readAdditionalSaveData(tag);
}
