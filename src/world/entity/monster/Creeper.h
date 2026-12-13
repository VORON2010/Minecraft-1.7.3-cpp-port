#pragma once

#include "world/entity/ai/Goal.h"
#include "world/entity/monster/Monster.h"

// 1.5.2 CreeperEntity on goals: the swell goal lights the fuse near its target
class Creeper : public Monster
{
private:
	int_t swell = 0;
	int_t oldSwell = 0;
	int_t maxSwell = 30;
	int_t explosionRadius = 3;

public:
	Creeper(Level &level);
	jstring getEncodeId() const override { return u"Creeper"; }
	bool useNewAi() override { return true; }
	int_t getMaxHealth() override { return 20; }
	int_t getMaxFallDistance() override;
	void tick() override;
	float getSwelling(float a) const;
	bool isPowered() const;
	void setPowered(bool powered);
	int_t getSwellDir() const;
	void setSwellDir(int_t dir);
	void onStruckByLightning(Entity &lightning) override;
	void die(Entity *source) override;
	bool doHurtTarget(Entity &target) override { (void)target; return true; }

protected:
	void causeFallDamage(float distance) override;
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	int_t getDeathLoot() override;
};

// 1.5.2 CreeperIgniteGoal (Mojang SwellGoal)
class SwellGoal : public Goal
{
	Creeper &creeper;
	std::shared_ptr<Mob> target;

public:
	explicit SwellGoal(Creeper &creeper);
	bool canUse() override;
	void start() override;
	void stop() override;
	void tick() override;
};
