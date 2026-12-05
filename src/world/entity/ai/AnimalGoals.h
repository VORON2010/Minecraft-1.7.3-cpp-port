#pragma once

#include <memory>

#include "world/entity/ai/Goal.h"
#include "java/Type.h"

class Animal;
class Mob;
class PathfinderMob;
class Player;
class Level;

// 1.5.2 EscapeDangerGoal (Mojang PanicGoal)
class PanicGoal : public Goal
{
	PathfinderMob &mob;
	float speed;
	double wantedX = 0.0, wantedY = 0.0, wantedZ = 0.0;

public:
	PanicGoal(PathfinderMob &mob, float speed);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
};

// 1.5.2 AnimalBreedGoal
class BreedGoal : public Goal
{
	Animal &animal;
	std::shared_ptr<Animal> partner;
	int_t loveTime = 0;
	float speed;

	std::shared_ptr<Animal> getFreePartner();
	void breed();

public:
	BreedGoal(Animal &animal, float speed);
	bool canUse() override;
	bool canContinueToUse() override;
	void stop() override;
	void tick() override;
};

// 1.5.2 TemptGoal
class TemptGoal : public Goal
{
	PathfinderMob &mob;
	float speed;
	double px = 0.0, py = 0.0, pz = 0.0, pRotX = 0.0, pRotY = 0.0;
	std::shared_ptr<Player> player;
	int_t calmDown = 0;
	bool running = false;
	int_t itemId;
	bool canScare;
	bool oldCanFloat = false;

public:
	TemptGoal(PathfinderMob &mob, float speed, int_t itemId, bool canScare);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
	bool isRunning() const { return running; }
};

// 1.5.2 FollowParentGoal
class FollowParentGoal : public Goal
{
	Animal &animal;
	std::shared_ptr<Animal> parent;
	float speed;
	int_t timeToRecalcPath = 0;

public:
	FollowParentGoal(Animal &animal, float speed);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
};

// 1.5.2 LookAroundGoal (Mojang RandomLookAroundGoal)
class RandomLookAroundGoal : public Goal
{
	Mob &mob;
	double relX = 0.0, relZ = 0.0;
	int_t lookTime = 0;

public:
	explicit RandomLookAroundGoal(Mob &mob);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void tick() override;
};

// 1.5.2 EatGrassGoal (Mojang EatTileGoal)
class EatTileGoal : public Goal
{
	Mob &mob;
	int_t eatAnimationTick = 0;

public:
	explicit EatTileGoal(Mob &mob);
	bool canUse() override;
	void start() override;
	void stop() override;
	bool canContinueToUse() override;
	void tick() override;
	int_t getEatAnimationTick() const { return eatAnimationTick; }
};

// 1.5.2 PlayerControlGoal (Mojang ControlledByPlayerGoal): a saddled pig and a carrot on a stick
class ControlledByPlayerGoal : public Goal
{
	Mob &mob;
	float maxSpeed;
	float speed = 0.0f;
	bool boosting = false;
	int_t boostTime = 0;
	int_t boostTimeTotal = 0;

	bool isStairsOrSlab(int_t tile) const;

public:
	ControlledByPlayerGoal(Mob &mob, float maxSpeed);
	void start() override;
	void stop() override;
	bool canUse() override;
	void tick() override;
	bool isBoosting() const { return boosting; }
	void boost();
	bool canBoost() const;
};
