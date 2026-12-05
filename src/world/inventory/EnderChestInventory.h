#pragma once

#include <memory>

#include "world/inventory/BasicInventory.h"

class EnderChestTileEntity;
class ListTag;

// 1.5.2 EnderChestInventory: 27 slots carried by the player, opened through any ender chest
class EnderChestInventory : public BasicInventory
{
private:
	EnderChestTileEntity *activeChest = nullptr;

public:
	EnderChestInventory() : BasicInventory(u"container.enderchest", 27) {}

	void setActiveChest(EnderChestTileEntity *chest) { activeChest = chest; }
	void load(ListTag &list);
	std::shared_ptr<ListTag> save() const;

	bool canInteractWith(Player &player) const override;
	void startOpen() override;
	void stopOpen() override;
};
