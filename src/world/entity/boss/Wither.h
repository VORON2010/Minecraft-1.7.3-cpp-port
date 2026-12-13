#pragma once

#include <memory>

#include "world/entity/ai/CombatGoals.h"
#include "world/entity/monster/Monster.h"

// 1.5.2 WitherEntity: a flying three-headed boss; the side heads pick their own targets
class Wither : public Monster, public RangedAttackMob
{
	float xRotHeads[2] = {0.0f, 0.0f};
	float yRotHeads[2] = {0.0f, 0.0f};
	float xRotOHeads[2] = {0.0f, 0.0f};
	float yRotOHeads[2] = {0.0f, 0.0f};
	int_t nextHeadUpdate[2] = {0, 0};
	int_t idleHeadUpdates[2] = {0, 0};
	int_t destroyBlocksTick = 0;
	std::weak_ptr<Mob> headTargets[3];

	double getHeadX(int_t head) const;
	double getHeadY(int_t head) const;
	double getHeadZ(int_t head) const;
	float rotlerp(float from, float to, float max) const;
	void performRangedAttack(int_t head, Mob &target);
	void performRangedAttack(int_t head, double tx, double ty, double tz, bool dangerous);
	std::shared_ptr<Mob> getHeadTarget(int_t head) const { return headTargets[head].lock(); }
	void setHeadTarget(int_t head, const std::shared_ptr<Mob> &target);

public:
	explicit Wither(Level &level);
	jstring getEncodeId() const override { return u"WitherBoss"; }
	bool useNewAi() override { return true; }
	bool isUndead() override { return true; }
	int_t getMaxHealth() override { return 300; }
	int_t getArmorValue() override { return 4; }
	jstring getTexture() override;
	void aiStep() override;
	void serverAiStep() override;
	void onSummoned() override;
	bool hurt(Entity *source, int_t dmg) override;
	void addEffect(const MobEffectInstance &effect) override { (void)effect; }
	int_t decreaseAirSupply(int_t air) override { return air; }
	float getBrightness(float a) override { (void)a; return 1.0f; }
	void performRangedAttack(Mob &target, float power) override;

	int_t getInvulnerableTicks() const;
	void setInvulnerableTicks(int_t ticks);
	int_t getSynchedHealth() const;
	bool isPowered() const;
	float getHeadYRot(int_t head) const { return yRotHeads[head]; }
	float getHeadXRot(int_t head) const { return xRotHeads[head]; }

protected:
	void checkDespawn() override { noActionTime = 0; }
	void causeFallDamage(float distance) override { (void)distance; }
	void dropDeathLoot() override;
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	jstring getAmbientSound() override { return u"mob.wither.idle"; }
	jstring getHurtSound() override { return u"mob.wither.hurt"; }
	jstring getDeathSound() override { return u"mob.wither.death"; }
};
