#pragma once

#include "world/entity/monster/Monster.h"

class Spider : public Monster
{
public:
	void playStepSound(int_t x, int_t y, int_t z, int_t tile) override;
	bool isArthropod() override { return true; }
	Spider(Level &level);
	jstring getEncodeId() const override { return u"Spider"; }
	double getRideHeight() override;
	bool onLadder() override;
	void setEntityVariety() override;
	bool canBeAffected(const MobEffectInstance &effect) override { return effect.getId() != MobEffect::poison.id && Monster::canBeAffected(effect); }

protected:
	std::shared_ptr<Entity> findAttackTarget() override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	void checkHurtTarget(Entity &entity, float distance) override;
	int_t getDeathLoot() override;
	void dropDeathLoot() override;
};
