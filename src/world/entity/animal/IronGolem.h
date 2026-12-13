#pragma once

#include "world/entity/PathfinderMob.h"

class Village;

// 1.5.2 IronGolemEntity: guards a village, throws monsters into the air, hands roses to village children
class IronGolem : public PathfinderMob
{
	int_t villageUpdateTime = 0;
	Village *village = nullptr;
	int_t attackAnimationTick = 0;
	int_t offerFlowerTick = 0;

public:
	explicit IronGolem(Level &level);

	jstring getEncodeId() const override { return u"VillagerGolem"; }
	bool useNewAi() override { return true; }
	int_t getMaxHealth() override { return 100; }
	void aiStep() override;
	bool canAttackType(Entity &target) override;
	bool doHurtTarget(Entity &target) override;
	void handleEntityEvent(byte_t event) override;
	void die(Entity *source) override;
	void doPush(Entity &entity) override;

	Village *getVillage() const { return village; }
	int_t getAttackAnimationTick() const { return attackAnimationTick; }
	int_t getOfferFlowerTick() const { return offerFlowerTick; }
	void offerFlower(bool offer);
	bool isPlayerCreated() const;
	void setPlayerCreated(bool created);

protected:
	void serverAiMobStep() override;
	int_t decreaseAirSupply(int_t air) override { return air; }
	void causeFallDamage(float distance) override { (void)distance; }
	bool canDespawn() override { return false; }
	int_t getAmbientSoundInterval() override { return 120; }
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	jstring getAmbientSound() override { return u""; }
	jstring getHurtSound() override { return u"mob.irongolem.hit"; }
	jstring getDeathSound() override { return u"mob.irongolem.death"; }
	void playStepSound(int_t x, int_t y, int_t z, int_t tile) override;
	void dropDeathLoot() override;
};
