#pragma once

#include <memory>
#include <vector>

#include "world/entity/ai/CombatGoals.h"
#include "world/entity/ai/Goal.h"
#include "java/Type.h"

class IronGolem;
class NavPath;
class PathfinderMob;
class Villager;
struct DoorInfo;

// 1.5.2 TrackIronGolemTargetGoal (Mojang DefendVillageTargetGoal): whoever hurt a villager, or a disliked player
class DefendVillageTargetGoal : public TargetGoal
{
	IronGolem &golem;
	std::shared_ptr<Mob> potentialTarget;

public:
	explicit DefendVillageTargetGoal(IronGolem &golem);
	bool canUse() override;
	void start() override;
};

// 1.5.2 IronGolemLookGoal (Mojang OfferFlowerGoal)
class OfferFlowerGoal : public Goal
{
	IronGolem &golem;
	std::shared_ptr<Villager> villager;
	int_t tick_ = 0;

public:
	explicit OfferFlowerGoal(IronGolem &golem);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
};

// 1.5.2 FollowGolemGoal (Mojang TakeFlowerGoal): a village child walks up and takes the rose
class TakeFlowerGoal : public Goal
{
	Villager &villager;
	std::shared_ptr<IronGolem> golem;
	int_t pickupTick = 0;
	bool takeFlower = false;

public:
	explicit TakeFlowerGoal(Villager &villager);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
};

// 1.5.2 WanderThroughVillageAtNightGoal (Mojang MoveThroughVillageGoal): patrols from door to door
class MoveThroughVillageGoal : public Goal
{
	struct VisitedDoor
	{
		int_t x, y, z;
	};

	PathfinderMob &mob;
	float speed;
	std::shared_ptr<NavPath> path;
	int_t doorX = 0, doorY = 0, doorZ = 0;
	bool onlyAtNight;
	std::vector<VisitedDoor> visited;

	bool findNextDoor();
	bool hasVisited(int_t x, int_t y, int_t z) const;

public:
	MoveThroughVillageGoal(PathfinderMob &mob, float speed, bool onlyAtNight);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
};
