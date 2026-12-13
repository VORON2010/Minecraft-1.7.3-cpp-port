#pragma once

#include "world/entity/animal/TamableAnimal.h"

class TemptGoal;

// 1.5.2 OcelotEntity: shy jungle cat, tamed with raw fish, hunts chickens, sits on chests and furnaces
class Ocelot : public TamableAnimal
{
	TemptGoal *temptGoal = nullptr;

public:
	explicit Ocelot(Level &level);

	jstring getEncodeId() const override { return u"Ozelot"; }
	bool useNewAi() override { return true; }
	int_t getMaxHealth() override { return 10; }
	jstring getTexture() override;
	bool doHurtTarget(Entity &target) override;
	bool hurt(Entity *source, int_t damage) override;
	bool interact(Player &player) override;
	bool isFood(const ItemInstance &item) const override;
	std::shared_ptr<Animal> getBreedOffspring(Animal &partner) override;
	bool canBreedWith(Animal &other) override;
	bool canSpawn() override;
	void setEntityVariety() override;

	int_t getCatType() const;
	void setCatType(int_t type);

protected:
	void serverAiMobStep() override;
	void causeFallDamage(float distance) override;
	void dropDeathLoot() override {}
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
	bool canDespawn() override;
	jstring getAmbientSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;
	float getSoundVolume() override;
	int_t getDeathLoot() override;
};
