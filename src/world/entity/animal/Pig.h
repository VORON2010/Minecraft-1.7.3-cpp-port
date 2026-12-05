#pragma once

#include "world/entity/animal/Animal.h"

class ControlledByPlayerGoal;

class Pig : public Animal
{
	ControlledByPlayerGoal *controlGoal = nullptr;

public:
	void playStepSound(int_t x, int_t y, int_t z, int_t tile) override;
	std::shared_ptr<Animal> getBreedOffspring(Animal &partner) override;
	Pig(Level &level);
	jstring getEncodeId() const override { return u"Pig"; }
	bool useNewAi() override { return true; }
	int_t getMaxHealth() override { return 10; }
	bool canBeControlledByRider() override;
	ControlledByPlayerGoal &getControlGoal() { return *controlGoal; }
	bool interact(Player &player) override;
	void onStruckByLightning(Entity &lightning) override;

protected:
	void causeFallDamage(float distance) override;
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	void dropDeathLoot() override;

public:
	bool isSaddled() const;
	void setSaddled(bool saddled);
};
