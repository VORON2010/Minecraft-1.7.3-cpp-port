#include "world/inventory/BeaconMenu.h"

#include "world/entity/player/InventoryPlayer.h"
#include "world/entity/player/Player.h"
#include "world/level/tile/entity/BeaconTileEntity.h"

bool BeaconMenu::PaymentSlot::mayPlace(const ItemInstance &item) const
{
	return !item.isEmpty() && BeaconTileEntity::isPayment(item);
}

BeaconMenu::BeaconMenu(InventoryPlayer &inventory, std::shared_ptr<BeaconTileEntity> beacon) : beacon(std::move(beacon))
{
	addSlot(std::make_unique<PaymentSlot>(*this->beacon, 0, 136, 110));
	const int_t left = 36;
	const int_t top = 137;
	for (int_t row = 0; row < 3; ++row)
		for (int_t column = 0; column < 9; ++column)
			addSlot(std::make_unique<Slot>(inventory, column + row * 9 + 9, left + column * 18, top + row * 18));
	for (int_t column = 0; column < 9; ++column)
		addSlot(std::make_unique<Slot>(inventory, column, left + column * 18, 58 + top));
}

bool BeaconMenu::canUse(Player &player) const
{
	return beacon->canInteractWith(player);
}

std::unique_ptr<ItemInstance> BeaconMenu::quickMoveStack(int_t slot)
{
	Slot &from = getSlot(slot);
	const ItemInstance *item = from.getItem();
	if (item == nullptr)
		return nullptr;
	if (slot == 0)
		return quickMoveStackTo(slot, 1, 37, true);
	Slot &payment = getPaymentSlot();
	if (!payment.hasItem() && payment.mayPlace(*item) && item->stackSize == 1)
		return quickMoveStackTo(slot, 0, 1, false);
	if (slot >= 1 && slot < 28)
		return quickMoveStackTo(slot, 28, 37, false);
	if (slot >= 28 && slot < 37)
		return quickMoveStackTo(slot, 1, 28, false);
	return quickMoveStackTo(slot, 1, 37, false);
}

