#include "world/inventory/EnderChestInventory.h"

#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "util/Memory.h"
#include "world/level/tile/entity/EnderChestTileEntity.h"

bool EnderChestInventory::canInteractWith(Player &player) const
{
	if (activeChest != nullptr && !activeChest->stillValid(player))
		return false;
	return BasicInventory::canInteractWith(player);
}

void EnderChestInventory::startOpen()
{
	if (activeChest != nullptr)
		activeChest->startOpen();
	BasicInventory::startOpen();
}

void EnderChestInventory::stopOpen()
{
	if (activeChest != nullptr)
		activeChest->stopOpen();
	BasicInventory::stopOpen();
	activeChest = nullptr;
}

void EnderChestInventory::load(ListTag &list)
{
	for (int_t i = 0; i < getContainerSize(); ++i)
		getItem(i) = ItemInstance();
	for (int_t i = 0; i < list.size(); ++i)
	{
		auto entry = std::dynamic_pointer_cast<CompoundTag>(list.get(i));
		if (entry == nullptr)
			continue;
		int_t slot = entry->getByte(u"Slot") & 255;
		if (slot >= 0 && slot < getContainerSize())
			getItem(slot) = ItemInstance(*entry);
	}
}

std::shared_ptr<ListTag> EnderChestInventory::save() const
{
	auto list = Util::make_shared<ListTag>();
	for (int_t i = 0; i < getContainerSize(); ++i)
	{
		const ItemInstance &item = getItem(i);
		if (item.isEmpty())
			continue;
		auto entry = Util::make_shared<CompoundTag>();
		entry->putByte(u"Slot", static_cast<byte_t>(i));
		item.save(*entry);
		list->add(entry);
	}
	return list;
}
