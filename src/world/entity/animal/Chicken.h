#pragma once

#include "world/entity/animal/Animal.h"

class Chicken : public Animal
{
public:
	void playStepSound(int_t x, int_t y, int_t z, int_t tile) override;
	std::shared_ptr<Animal> getBreedOffspring(Animal &partner) override;
	float flap = 0.0f;
	float flapSpeed = 0.0f;
	float oFlapSpeed = 0.0f;
	float oFlap = 0.0f;
	float flapping = 1.0f;
	int_t eggTime = 0;

	Chicken(Level &level);
	jstring getEncodeId() const override { return u"Chicken"; }
	bool useNewAi() override { return true; }
	int_t getMaxHealth() override { return 4; }
	void aiStep() override;

protected:
	void causeFallDamage(float distance) override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	int_t getDeathLoot() override;
	void dropDeathLoot() override;
};
