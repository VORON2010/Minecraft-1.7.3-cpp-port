#pragma once

#include "world/entity/monster/Zombie.h"
#include "world/item/ItemInstance.h"

class PigZombie : public Zombie
{
private:
	int_t angerTime = 0;
	int_t playAngrySoundIn = 0;

public:
	PigZombie(Level &level);
	jstring getEncodeId() const override { return u"PigZombie"; }
	void tick() override;
	bool hurt(Entity *source, int_t damage) override;
	bool canSpawn() override;
	// 1.5.2 ZombiePigmanEntity.aiEnabled: still the old AI
	bool useNewAi() override { return false; }
	jstring getTexture() override { return u"/mob/pigzombie.png"; }
	bool interact(Player &player) override { (void)player; return false; }
	void setEntityVariety() override;
	int_t getAttackDamage(Entity &target) override;

protected:
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	std::shared_ptr<Entity> findAttackTarget() override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	int_t getDeathLoot() override;
	void dropDeathLoot() override;
	void dropRareDeathLoot(int_t chance) override;
	void populateDefaultEquipmentSlots() override;

private:
	void becomeAngryAt(Entity &target);
};
