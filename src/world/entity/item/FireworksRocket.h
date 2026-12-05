#pragma once

#include "world/entity/Entity.h"
#include "world/item/ItemInstance.h"

// 1.5.2 FireworksEntity
class FireworksRocket : public Entity
{
private:
	int_t life = 0;
	int_t lifetime = 0;
	ItemInstance item;

public:
	explicit FireworksRocket(Level &level);
	FireworksRocket(Level &level, double x, double y, double z, const ItemInstance &stack);

	jstring getEncodeId() const override { return u"FireworksRocketEntity"; }
	const ItemInstance &getItem() const { return item; }
	int_t getLife() const { return life; }
	int_t getLifetime() const { return lifetime; }

	bool shouldRenderAtSqrDistance(double distance) override { return distance < 4096.0; }
	void lerpMotion(double x, double y, double z) override;
	void tick() override;
	float getShadowHeightOffs() override { return 0.0f; }
	bool isPickable() override { return false; }

protected:
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
};
