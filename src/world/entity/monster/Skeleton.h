#pragma once

#include <memory>

#include "world/entity/ai/CombatGoals.h"
#include "world/entity/monster/Monster.h"
#include "world/item/ItemInstance.h"

// 1.5.2 SkeletonEntity: bow or sword picked by what it holds; type 1 is the wither skeleton of the Nether
class Skeleton : public Monster, public RangedAttackMob
{
	RangedAttackGoal *rangedGoal = nullptr;
	MeleeAttackGoal *meleeGoal = nullptr;
	std::unique_ptr<Goal> rangedGoalOwned;
	std::unique_ptr<Goal> meleeGoalOwned;

	void addAttackGoal(bool ranged);

public:
	Skeleton(Level &level);
	~Skeleton() override;
	jstring getEncodeId() const override { return u"Skeleton"; }
	bool useNewAi() override { return true; }
	bool isUndead() override { return true; }
	int_t getMaxHealth() override { return 20; }
	jstring getTexture() override;
	void aiStep() override;
	void die(Entity *source) override;
	bool doHurtTarget(Entity &target) override;
	int_t getAttackDamage(Entity &target) override;
	void setEntityVariety() override;
	void setEquipment(int_t slot, const ItemInstance &item) override;
	void performRangedAttack(Mob &target, float power) override;
	void playStepSound(int_t x, int_t y, int_t z, int_t tile) override;

	int_t getSkeletonType() const;
	void setSkeletonType(int_t type);
	void reassessWeaponGoal();

protected:
	void populateDefaultEquipmentSlots() override;
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	void dropDeathLoot() override;
	void dropRareDeathLoot(int_t chance) override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	int_t getDeathLoot() override;
};
