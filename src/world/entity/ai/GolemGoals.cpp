#include "world/entity/ai/GolemGoals.h"

#include <limits>

#include "util/Mth.h"
#include "world/entity/PathfinderMob.h"
#include "world/entity/ai/Controls.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/ai/RandomPos.h"
#include "world/entity/animal/IronGolem.h"
#include "world/entity/npc/Villager.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"
#include "world/phys/AABB.h"
#include "world/phys/Vec3.h"
#include "world/village/Village.h"

DefendVillageTargetGoal::DefendVillageTargetGoal(IronGolem &golem) : TargetGoal(golem, 16.0f, false, true), golem(golem)
{
	setFlags(1);
}

bool DefendVillageTargetGoal::canUse()
{
	Village *village = golem.getVillage();
	if (village == nullptr)
		return false;
	potentialTarget = village->getClosestAggressor(golem);
	if (canAttack(potentialTarget.get(), false))
		return true;
	if (mob.getRandom().nextInt(20) != 0)
		return false;
	potentialTarget = village->getClosestBadStandingPlayer(golem);
	return canAttack(potentialTarget.get(), false);
}

void DefendVillageTargetGoal::start()
{
	golem.setAttackTarget(potentialTarget);
	TargetGoal::start();
}

OfferFlowerGoal::OfferFlowerGoal(IronGolem &golem) : golem(golem)
{
	setFlags(3);
}

bool OfferFlowerGoal::canUse()
{
	if (!golem.level.isDay())
		return false;
	if (golem.getRandom().nextInt(8000) != 0)
		return false;
	villager = nullptr;
	double best = std::numeric_limits<double>::max();
	AABB *area = golem.bb.grow(6.0, 2.0, 6.0);
	for (const auto &entity : golem.level.getEntities(&golem, *area))
	{
		auto candidate = std::dynamic_pointer_cast<Villager>(entity);
		if (candidate == nullptr)
			continue;
		double dist = golem.distanceToSqr(*candidate);
		if (dist <= best)
		{
			best = dist;
			villager = candidate;
		}
	}
	return villager != nullptr;
}

bool OfferFlowerGoal::canContinueToUse()
{
	return tick_ > 0;
}

void OfferFlowerGoal::start()
{
	tick_ = 400;
	golem.offerFlower(true);
}

void OfferFlowerGoal::stop()
{
	golem.offerFlower(false);
	villager = nullptr;
}

void OfferFlowerGoal::tick()
{
	golem.getLookControl().setLookAt(*villager, 30.0f, 30.0f);
	--tick_;
}

TakeFlowerGoal::TakeFlowerGoal(Villager &villager) : villager(villager)
{
	setFlags(3);
}

bool TakeFlowerGoal::canUse()
{
	if (villager.getAge() >= 0)
		return false;
	if (!villager.level.isDay())
		return false;
	golem = nullptr;
	AABB *area = villager.bb.grow(6.0, 2.0, 6.0);
	for (const auto &entity : villager.level.getEntities(&villager, *area))
	{
		auto candidate = std::dynamic_pointer_cast<IronGolem>(entity);
		if (candidate != nullptr && candidate->getOfferFlowerTick() > 0)
		{
			golem = candidate;
			break;
		}
	}
	return golem != nullptr;
}

bool TakeFlowerGoal::canContinueToUse()
{
	return golem->getOfferFlowerTick() > 0;
}

void TakeFlowerGoal::start()
{
	pickupTick = villager.getRandom().nextInt(320);
	takeFlower = false;
	golem->getNavigation().stop();
}

void TakeFlowerGoal::stop()
{
	golem = nullptr;
	villager.getNavigation().stop();
}

void TakeFlowerGoal::tick()
{
	villager.getLookControl().setLookAt(*golem, 30.0f, 30.0f);
	if (golem->getOfferFlowerTick() == pickupTick)
	{
		villager.getNavigation().moveTo(*golem, 0.15f);
		takeFlower = true;
	}
	if (takeFlower && villager.distanceToSqr(*golem) < 4.0)
	{
		golem->offerFlower(false);
		villager.getNavigation().stop();
	}
}

MoveThroughVillageGoal::MoveThroughVillageGoal(PathfinderMob &mob, float speed, bool onlyAtNight)
	: mob(mob), speed(speed), onlyAtNight(onlyAtNight)
{
	setFlags(1);
}

bool MoveThroughVillageGoal::canUse()
{
	if (visited.size() > 15)
		visited.erase(visited.begin());
	if (onlyAtNight && mob.level.isDay())
		return false;
	if (!findNextDoor())
		return false;
	PathNavigation &nav = mob.getNavigation();
	bool oldCanOpenDoors = nav.getCanOpenDoors();
	nav.setCanOpenDoors(false);
	path = nav.createPath(doorX, doorY, doorZ);
	nav.setCanOpenDoors(oldCanOpenDoors);
	if (path != nullptr)
		return true;
	Vec3 pos(0.0, 0.0, 0.0);
	if (!RandomPos::getPosTowards(mob, 10, 7, Vec3(doorX, doorY, doorZ), pos))
		return false;
	nav.setCanOpenDoors(false);
	path = nav.createPath(pos.x, pos.y, pos.z);
	nav.setCanOpenDoors(oldCanOpenDoors);
	return path != nullptr;
}

bool MoveThroughVillageGoal::canContinueToUse()
{
	if (mob.getNavigation().isDone())
		return false;
	float dist = mob.bbWidth + 4.0f;
	return mob.distanceToSqr(doorX, doorY, doorZ) > static_cast<double>(dist * dist);
}

void MoveThroughVillageGoal::start()
{
	mob.getNavigation().moveTo(path, speed);
}

void MoveThroughVillageGoal::stop()
{
	if (mob.getNavigation().isDone() || mob.distanceToSqr(doorX, doorY, doorZ) < 16.0)
		visited.push_back({doorX, doorY, doorZ});
}

bool MoveThroughVillageGoal::findNextDoor()
{
	Village *village = mob.level.getVillages().getClosestVillage(Mth::floor(mob.x), Mth::floor(mob.y), Mth::floor(mob.z), 0);
	if (village == nullptr)
		return false;
	const DoorInfo *best = nullptr;
	int_t bestDist = std::numeric_limits<int_t>::max();
	for (const auto &door : village->getDoorInfos())
	{
		int_t dist = door->distanceToSqr(Mth::floor(mob.x), Mth::floor(mob.y), Mth::floor(mob.z));
		if (dist < bestDist && !hasVisited(door->x, door->y, door->z))
		{
			best = door.get();
			bestDist = dist;
		}
	}
	if (best == nullptr)
		return false;
	doorX = best->x;
	doorY = best->y;
	doorZ = best->z;
	return true;
}

bool MoveThroughVillageGoal::hasVisited(int_t x, int_t y, int_t z) const
{
	for (const VisitedDoor &door : visited)
		if (door.x == x && door.y == y && door.z == z)
			return true;
	return false;
}
