#pragma once

#include <memory>

#include "world/inventory/Container.h"
#include "world/inventory/Slot.h"

class BeaconTileEntity;
class InventoryPlayer;

// 1.5.2 BeaconMenu: one payment slot and the player's inventory
class BeaconMenu : public Container
{
	class PaymentSlot : public Slot
	{
	public:
		using Slot::Slot;
		bool mayPlace(const ItemInstance &item) const override;
		int_t getMaxStackSize() const override { return 1; }
	};

	std::shared_ptr<BeaconTileEntity> beacon;

public:
	BeaconMenu(InventoryPlayer &inventory, std::shared_ptr<BeaconTileEntity> beacon);

	BeaconTileEntity &getBeacon() { return *beacon; }
	Slot &getPaymentSlot() { return getSlot(0); }
	bool canUse(Player &player) const override;
	std::unique_ptr<ItemInstance> quickMoveStack(int_t slot) override;
};
