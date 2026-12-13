#pragma once

#include "world/entity/ai/CombatGoals.h"
#include "world/entity/monster/Monster.h"

// 1.5.2 WitchEntity: throws splash potions and drinks her own when hurt, burning or far from her target
class Witch : public Monster, public RangedAttackMob
{
	int_t usingTime = 0;
	Entity *currentHurtSource = nullptr;

public:
	explicit Witch(Level &level);
	jstring getEncodeId() const override { return u"Witch"; }
	bool useNewAi() override { return true; }
	int_t getMaxHealth() override { return 26; }
	bool isDrinkingPotion() const;
	void setUsingItem(bool drinking);
	void aiStep() override;
	bool hurt(Entity *source, int_t dmg) override;
	float getSpeedModifier() override;
	void performRangedAttack(Mob &target, float power) override;
	void spawnMagicParticles();

protected:
	void actuallyHurt(int_t dmg) override;
	void dropDeathLoot() override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
};
