#pragma once

#include "world/inventory/IInventory.h"
#include "world/level/tile/entity/TileEntity.h"

class MobEffect;

// 1.5.2 BeaconBlockEntity
class BeaconTileEntity : public TileEntity, public IInventory
{
private:
	long_t lastBeamRenderTime = 0;
	float beamAngle = 0.0f;
	bool active = false;
	int_t levels = -1;
	int_t primaryEffect = 0;
	int_t secondaryEffect = 0;
	ItemInstance payment;
	jstring customName;

	void spreadEffects();
	void updateLevels();

public:
	// effects by pyramid level: 1 speed/haste, 2 resistance/jump, 3 strength, 4 regeneration
	static const int_t EFFECT_COUNT[4];
	static MobEffect *const *effectsForLevel(int_t level);

	jstring getEncodeId() const override { return u"Beacon"; }
	void tick() override;
	void load(CompoundTag &tag) override;
	void save(CompoundTag &tag) override;

	float getBeamAngle();
	int_t getPrimaryEffect() const { return primaryEffect; }
	int_t getSecondaryEffect() const { return secondaryEffect; }
	int_t getLevels() const { return levels; }
	void setLevels(int_t value) { levels = value; }
	void setPrimaryEffect(int_t id);
	void setSecondaryEffect(int_t id);
	void setCustomName(const jstring &name) { customName = name; }
	static bool isPayment(const ItemInstance &item);

	int_t getSizeInventory() const override { return 1; }
	ItemInstance *getStackInSlot(int_t slot) override { return slot == 0 && !payment.isEmpty() ? &payment : nullptr; }
	const ItemInstance *getStackInSlot(int_t slot) const override { return slot == 0 && !payment.isEmpty() ? &payment : nullptr; }
	ItemInstance decrStackSize(int_t slot, int_t count) override;
	void setInventorySlotContents(int_t slot, const ItemInstance &item) override;
	jstring getInvName() const override { return customName.empty() ? u"container.beacon" : customName; }
	int_t getInventoryStackLimit() const override { return 1; }
	void onInventoryChanged() override { setChanged(); }
	bool canInteractWith(Player &player) const override;
};
