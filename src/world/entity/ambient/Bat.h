#pragma once

#include "world/entity/Mob.h"

// 1.5.2 BatEntity (an AmbientMobEntity): hangs upside down under blocks and flutters about at random
class Bat : public Mob
{
	bool hasTarget = false;
	int_t targetX = 0, targetY = 0, targetZ = 0;

public:
	explicit Bat(Level &level);
	jstring getEncodeId() const override { return u"Bat"; }
	bool useNewAi() override { return true; }
	int_t getMaxHealth() override { return 6; }
	bool isPushable() override { return false; }
	void doPush(Entity &entity) override { (void)entity; }
	bool isResting() const;
	void setResting(bool resting);
	void tick() override;
	bool hurt(Entity *source, int_t dmg) override;
	bool canSpawn() override;
	float getVoicePitch() override { return Mob::getVoicePitch() * 0.95f; }

protected:
	void serverAiMobStep() override;
	void causeFallDamage(float distance) override { (void)distance; }
	float getSoundVolume() override { return 0.1f; }
	jstring getAmbientSound() override;
	jstring getHurtSound() override { return u"mob.bat.hurt"; }
	jstring getDeathSound() override { return u"mob.bat.death"; }
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
};
