#pragma once

#include "world/entity/item/HangingEntity.h"
#include "world/item/ItemInstance.h"

// 1.5.2 ItemFrameEntity
class ItemFrame : public HangingEntity
{
private:
	float dropChance = 1.0f;
	ItemInstance item;
	int_t itemRotation = 0;

public:
	explicit ItemFrame(Level &level);
	ItemFrame(Level &level, int_t x, int_t y, int_t z, int_t dir);

	jstring getEncodeId() const override { return u"ItemFrame"; }
	int_t getWidth() const override { return 9; }
	int_t getHeight() const override { return 9; }
	bool shouldRenderAtSqrDistance(double distance) override;
	void onAttack() override;
	bool interact(Player &player) override;

	const ItemInstance &getItem() const { return item; }
	void setItem(const ItemInstance &stack);
	int_t getRotation() const { return itemRotation; }
	void setRotation(int_t rotation) { itemRotation = rotation % 4; }

protected:
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
};
