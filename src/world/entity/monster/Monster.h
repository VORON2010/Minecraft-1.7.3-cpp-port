#pragma once

#include "world/entity/PathfinderMob.h"

class Monster : public PathfinderMob
{
protected:
	int_t attackDamage = 2;

public:
	Monster(Level &level);
	jstring getEncodeId() const override { return u"Monster"; }
	void tick() override;
	void aiStep() override;
	float getHeadHeight() override;
	bool hurt(Entity *source, int_t damage) override;
	bool canSpawn() override;
	// 1.5.2 MonsterEntity.tryDamage: strength, weakness and the enchantments on the held item
	bool doHurtTarget(Entity &target) override;
	virtual int_t getAttackDamage(Entity &target) { (void)target; return attackDamage; }

protected:
	std::shared_ptr<Entity> findAttackTarget() override;
	void checkHurtTarget(Entity &entity, float distance) override;
	float getWalkTargetValue(int_t x, int_t y, int_t z) override;
};
