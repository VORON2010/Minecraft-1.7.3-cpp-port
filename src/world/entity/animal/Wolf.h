#pragma once

#include "world/entity/animal/TamableAnimal.h"

// 1.5.2 WolfEntity: goal AI, tamed with bones, coloured collar, begs for food, breeds on meat
class Wolf : public TamableAnimal
{
private:
	float interestedAngle = 0.0f;
	float interestedAngleO = 0.0f;
	bool wet = false;
	bool isShaking = false;
	float shakeAnim = 0.0f;
	float shakeAnimO = 0.0f;

public:
	explicit Wolf(Level &level);

	jstring getEncodeId() const override { return u"Wolf"; }
	bool useNewAi() override { return true; }
	void setAttackTarget(const std::shared_ptr<Mob> &target) override;
	int_t getMaxHealth() override { return isTame() ? 20 : 8; }
	jstring getTexture() override;
	void aiStep() override;
	void tick() override;
	float getHeadHeight() override;
	int_t getMaxHeadXRot() override;
	bool hurt(Entity *source, int_t damage) override;
	bool doHurtTarget(Entity &target) override;
	bool interact(Player &player) override;
	void handleEntityEvent(byte_t event) override;
	bool isFood(const ItemInstance &item) const override;
	int_t getMaxSpawnClusterSize() override { return 8; }
	std::shared_ptr<Animal> getBreedOffspring(Animal &partner) override;
	bool canBreedWith(Animal &other) override;
	void playStepSound(int_t x, int_t y, int_t z, int_t tile) override;

	bool isAngry() const;
	void setAngry(bool angry);
	int_t getCollarColor() const;
	void setCollarColor(int_t color);
	void setIsInterested(bool interested);
	bool isInterested() const;

	// what the model and renderer read
	bool wetForShading() const { return wet; }
	float getWetShade(float a) const;
	float getBodyRollAngle(float a, float offset) const;
	float getHeadRollAngle(float a) const;
	float getTailAngle();

protected:
	void serverAiMobStep() override;
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	bool canDespawn() override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	float getSoundVolume() override;
	int_t getDeathLoot() override;
};
