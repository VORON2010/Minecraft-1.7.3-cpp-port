#pragma once

#include "world/entity/monster/Monster.h"

// 1.5.2 ZombieEntity: goal AI, breaks doors on hard, babies, zombie villagers that can be cured
class Zombie : public Monster
{
	int_t conversionTime = 0;

public:
	Zombie(Level &level);
	jstring getEncodeId() const override { return u"Zombie"; }
	bool useNewAi() override { return true; }
	bool isUndead() override { return true; }
	int_t getMaxHealth() override { return 20; }
	jstring getTexture() override;
	float getSpeedModifier() override;
	void aiStep() override;
	void tick() override;
	bool doHurtTarget(Entity &target) override;
	int_t getAttackDamage(Entity &target) override;
	void killed(Mob &victim) override;
	void setEntityVariety() override;
	bool interact(Player &player) override;
	void handleEntityEvent(byte_t event) override;
	void playStepSound(int_t x, int_t y, int_t z, int_t tile) override;

	bool isBaby() override;
	void setBaby(bool baby);
	bool isVillager() const;
	void setVillager(bool villager);
	bool isConverting() const;

protected:
	void actuallyHurt(int_t dmg) override;
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	int_t getDeathLoot() override;
	void dropRareDeathLoot(int_t chance) override;
	void populateDefaultEquipmentSlots() override;
	void startConverting(int_t time);
	void finishConversion();
	int_t getConversionProgress();
};
