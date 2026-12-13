#pragma once

#include "world/entity/animal/Animal.h"

class EatTileGoal;

class Sheep : public Animal
{
	int_t eatAnimationTick = 0;
	EatTileGoal *eatTileGoal = nullptr;

public:
	// 1.5.2 setEntityVariety: a natural sheep gets a random fleece colour
	void setEntityVariety() override;
	// 1.5.2 SheepEntity.DYE_COLORS, by wool data
	static const float COLORS[16][3];

	void playStepSound(int_t x, int_t y, int_t z, int_t tile) override;
	std::shared_ptr<Animal> getBreedOffspring(Animal &partner) override;
	Sheep(Level &level);
	jstring getEncodeId() const override { return u"Sheep"; }
	bool useNewAi() override { return true; }
	int_t getMaxHealth() override { return 8; }
	void ate() override;
	void handleEntityEvent(byte_t event) override;
	float getHeadEatPositionScale(float a) const;
	float getHeadEatAngleScale(float a) const;
	bool interact(Player &player) override;

protected:
	void serverAiStep() override;
	void dropDeathLoot() override;
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;

public:
	int_t getFleeceColor() const;
	void setFleeceColor(int_t color);
	bool isSheared() const;
	void setSheared(bool sheared);
	static int_t getRandomFleeceColor(Random &random);
};
