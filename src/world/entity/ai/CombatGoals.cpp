#include "world/entity/ai/CombatGoals.h"

#include <algorithm>
#include <cmath>
#include <typeinfo>
#include <vector>

#include "util/Mth.h"
#include "world/entity/PathfinderMob.h"
#include "world/entity/ai/Controls.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/ai/RandomPos.h"
#include "world/entity/animal/TamableAnimal.h"
#include "world/entity/animal/Wolf.h"
#include "world/entity/player/Player.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/phys/AABB.h"
#include "world/phys/Vec3.h"

TargetGoal::TargetGoal(Mob &mob, float within, bool mustSee, bool mustReach)
	: mob(mob), within(within), mustSee(mustSee), mustReach(mustReach)
{
}

bool TargetGoal::canContinueToUse()
{
	std::shared_ptr<Mob> target = mob.getAttackTarget();
	if (target == nullptr || !target->isAlive())
		return false;
	if (mob.distanceToSqr(*target) > static_cast<double>(within * within))
		return false;
	if (mustSee)
	{
		if (mob.canSeeCached(*target))
			unseenTicks = 0;
		else if (++unseenTicks > 60)
			return false;
	}
	return true;
}

void TargetGoal::start()
{
	reachCache = 0;
	reachCacheTime = 0;
	unseenTicks = 0;
}

void TargetGoal::stop()
{
	mob.setAttackTarget(nullptr);
}

bool TargetGoal::canAttack(Mob *target, bool allowInvulnerable)
{
	if (target == nullptr || target == &mob || !target->isAlive() || !mob.canAttackType(*target))
		return false;
	auto *tamable = dynamic_cast<TamableAnimal *>(&mob);
	if (tamable != nullptr && tamable->isTame())
	{
		auto *otherTamable = dynamic_cast<TamableAnimal *>(target);
		if (otherTamable != nullptr && otherTamable->isTame())
			return false;
		if (target == tamable->getOwner().get())
			return false;
	}
	else if (auto *player = dynamic_cast<Player *>(target))
	{
		if (!allowInvulnerable && player->abilities.invulnerable)
			return false;
	}
	if (!mob.isWithinRestriction(Mth::floor(target->x), Mth::floor(target->y), Mth::floor(target->z)))
		return false;
	if (mustSee && !mob.canSeeCached(*target))
		return false;
	if (mustReach)
	{
		if (--reachCacheTime <= 0)
			reachCache = 0;
		if (reachCache == 0)
			reachCache = canReach(*target) ? 1 : 2;
		if (reachCache == 2)
			return false;
	}
	return true;
}

bool TargetGoal::canReach(Mob &target)
{
	reachCacheTime = 10 + mob.getRandom().nextInt(5);
	std::shared_ptr<NavPath> path = mob.getNavigation().createPath(target);
	if (path == nullptr)
		return false;
	Node *last = path->last();
	if (last == nullptr)
		return false;
	int_t dx = last->x - Mth::floor(target.x);
	int_t dz = last->z - Mth::floor(target.z);
	return static_cast<double>(dx * dx + dz * dz) <= 2.25;
}

NearestAttackableTargetGoal::NearestAttackableTargetGoal(Mob &mob, Selector type, bool players, float within, int_t randomInterval, bool mustSee, bool mustReach)
	: TargetGoal(mob, within, mustSee, mustReach), type(std::move(type)), players(players), randomInterval(randomInterval)
{
	setFlags(1);
}

bool NearestAttackableTargetGoal::canUse()
{
	if (randomInterval > 0 && mob.getRandom().nextInt(randomInterval) != 0)
		return false;
	if (players)
	{
		std::shared_ptr<Player> player = mob.level.getNearestAttackablePlayer(mob, within);
		if (canAttack(player.get(), false))
		{
			target = player;
			return true;
		}
		return false;
	}
	std::vector<std::shared_ptr<Mob>> candidates;
	AABB *area = mob.bb.grow(within, 4.0, within);
	for (const auto &entity : mob.level.getEntities(&mob, *area))
	{
		auto other = std::dynamic_pointer_cast<Mob>(entity);
		if (other != nullptr && type(*other))
			candidates.push_back(other);
	}
	std::stable_sort(candidates.begin(), candidates.end(), [this](const std::shared_ptr<Mob> &a, const std::shared_ptr<Mob> &b) {
		return mob.distanceToSqr(*a) < mob.distanceToSqr(*b);
	});
	for (const auto &candidate : candidates)
		if (canAttack(candidate.get(), false))
		{
			target = candidate;
			return true;
		}
	return false;
}

void NearestAttackableTargetGoal::start()
{
	mob.setAttackTarget(target);
	TargetGoal::start();
}

HurtByTargetGoal::HurtByTargetGoal(Mob &mob, bool alertSameType) : TargetGoal(mob, 16.0f, false), alertSameType(alertSameType)
{
	setFlags(1);
}

bool HurtByTargetGoal::canUse()
{
	return canAttack(mob.getLastHurtByMob().get(), true);
}

bool HurtByTargetGoal::canContinueToUse()
{
	std::shared_ptr<Mob> attacker = mob.getLastHurtByMob();
	return attacker != nullptr && attacker != oldHurtByMob.lock();
}

void HurtByTargetGoal::start()
{
	std::shared_ptr<Mob> attacker = mob.getLastHurtByMob();
	mob.setAttackTarget(attacker);
	oldHurtByMob = attacker;
	if (alertSameType)
	{
		AABB *area = AABB::newTemp(mob.x, mob.y, mob.z, mob.x + 1.0, mob.y + 1.0, mob.z + 1.0)->grow(within, 10.0, within);
		for (const auto &entity : mob.level.getEntities(&mob, *area))
		{
			auto other = std::dynamic_pointer_cast<Mob>(entity);
			if (other != nullptr && typeid(*other) == typeid(mob) && other->getAttackTarget() == nullptr)
				other->setAttackTarget(attacker);
		}
	}
	TargetGoal::start();
}

void HurtByTargetGoal::stop()
{
	std::shared_ptr<Mob> target = mob.getAttackTarget();
	auto *player = dynamic_cast<Player *>(target.get());
	if (player != nullptr && player->abilities.invulnerable)
		TargetGoal::stop();
}

OwnerHurtByTargetGoal::OwnerHurtByTargetGoal(TamableAnimal &tameAnimal) : TargetGoal(tameAnimal, 32.0f, false), tameAnimal(tameAnimal)
{
	setFlags(1);
}

bool OwnerHurtByTargetGoal::canUse()
{
	if (!tameAnimal.isTame())
		return false;
	std::shared_ptr<Mob> owner = tameAnimal.getOwner();
	if (owner == nullptr)
		return false;
	ownerLastHurtBy = owner->getLastHurtByMob();
	return canAttack(ownerLastHurtBy.get(), false);
}

void OwnerHurtByTargetGoal::start()
{
	mob.setAttackTarget(ownerLastHurtBy);
	TargetGoal::start();
}

OwnerHurtTargetGoal::OwnerHurtTargetGoal(TamableAnimal &tameAnimal) : TargetGoal(tameAnimal, 32.0f, false), tameAnimal(tameAnimal)
{
	setFlags(1);
}

bool OwnerHurtTargetGoal::canUse()
{
	if (!tameAnimal.isTame())
		return false;
	std::shared_ptr<Mob> owner = tameAnimal.getOwner();
	if (owner == nullptr)
		return false;
	ownerLastHurt = owner->getLastHurtMob();
	return canAttack(ownerLastHurt.get(), false);
}

void OwnerHurtTargetGoal::start()
{
	mob.setAttackTarget(ownerLastHurt);
	TargetGoal::start();
}

NonTameRandomTargetGoal::NonTameRandomTargetGoal(TamableAnimal &mob, Selector type, float within, int_t randomInterval, bool mustSee)
	: NearestAttackableTargetGoal(mob, std::move(type), false, within, randomInterval, mustSee), tamableMob(mob)
{
}

bool NonTameRandomTargetGoal::canUse()
{
	return tamableMob.isTame() ? false : NearestAttackableTargetGoal::canUse();
}

MeleeAttackGoal::MeleeAttackGoal(Mob &mob, float speed, bool trackTarget, std::function<bool(Entity &)> attackType)
	: mob(mob), speed(speed), trackTarget(trackTarget), attackType(std::move(attackType))
{
	setFlags(3);
}

bool MeleeAttackGoal::canUse()
{
	std::shared_ptr<Mob> bestTarget = mob.getAttackTarget();
	if (bestTarget == nullptr)
		return false;
	if (attackType != nullptr && !attackType(*bestTarget))
		return false;
	target = bestTarget;
	path = mob.getNavigation().createPath(*target);
	return path != nullptr;
}

bool MeleeAttackGoal::canContinueToUse()
{
	std::shared_ptr<Mob> bestTarget = mob.getAttackTarget();
	if (bestTarget == nullptr || !target->isAlive())
		return false;
	if (!trackTarget)
		return !mob.getNavigation().isDone();
	return mob.isWithinRestriction(Mth::floor(target->x), Mth::floor(target->y), Mth::floor(target->z));
}

void MeleeAttackGoal::start()
{
	mob.getNavigation().moveTo(path, speed);
	timeToRecalcPath = 0;
}

void MeleeAttackGoal::stop()
{
	target = nullptr;
	mob.getNavigation().stop();
}

void MeleeAttackGoal::tick()
{
	mob.getLookControl().setLookAt(*target, 30.0f, 30.0f);
	if ((trackTarget || mob.canSeeCached(*target)) && --timeToRecalcPath <= 0)
	{
		timeToRecalcPath = 4 + mob.getRandom().nextInt(7);
		mob.getNavigation().moveTo(*target, speed);
	}
	attackTime = std::max<int_t>(attackTime - 1, 0);
	double meleeRange = static_cast<double>(mob.bbWidth * 2.0f * mob.bbWidth * 2.0f);
	if (mob.distanceToSqr(target->x, target->bb.y0, target->z) > meleeRange)
		return;
	if (attackTime > 0)
		return;
	attackTime = 20;
	ItemInstance *carried = mob.getCarriedItem();
	if (carried != nullptr && !carried->isEmpty())
		mob.swingArm();
	mob.setLastHurtMob(target);
	mob.doHurtTarget(*target);
}

LeapAtTargetGoal::LeapAtTargetGoal(Mob &mob, float yd) : mob(mob), yd(yd)
{
	setFlags(5);
}

bool LeapAtTargetGoal::canUse()
{
	target = mob.getAttackTarget();
	if (target == nullptr)
		return false;
	double dist = mob.distanceToSqr(*target);
	if (dist < 4.0 || dist > 16.0)
		return false;
	return mob.onGround && mob.getRandom().nextInt(5) == 0;
}

bool LeapAtTargetGoal::canContinueToUse()
{
	return !mob.onGround;
}

void LeapAtTargetGoal::start()
{
	double dx = target->x - mob.x;
	double dz = target->z - mob.z;
	float dist = Mth::sqrt(dx * dx + dz * dz);
	mob.xd += dx / dist * 0.5 * 0.8f + mob.xd * 0.2f;
	mob.zd += dz / dist * 0.5 * 0.8f + mob.zd * 0.2f;
	mob.yd = yd;
}

RangedAttackGoal::RangedAttackGoal(Mob &mob, RangedAttackMob &ranged, float speed, int_t attackIntervalMin, int_t attackIntervalMax, float attackRadius)
	: mob(mob), rangedAttackMob(ranged), speed(speed), attackIntervalMin(attackIntervalMin), attackIntervalMax(attackIntervalMax),
	  attackRadius(attackRadius), attackRadiusSqr(attackRadius * attackRadius)
{
	setFlags(3);
}

bool RangedAttackGoal::canUse()
{
	std::shared_ptr<Mob> bestTarget = mob.getAttackTarget();
	if (bestTarget == nullptr)
		return false;
	target = bestTarget;
	return true;
}

bool RangedAttackGoal::canContinueToUse()
{
	return canUse() || !mob.getNavigation().isDone();
}

void RangedAttackGoal::stop()
{
	target = nullptr;
	seeTime = 0;
	attackTime = -1;
}

void RangedAttackGoal::tick()
{
	double dist = mob.distanceToSqr(target->x, target->bb.y0, target->z);
	bool canSee = mob.canSeeCached(*target);
	if (canSee)
		++seeTime;
	else
		seeTime = 0;
	if (!(dist > static_cast<double>(attackRadiusSqr)) && seeTime >= 20)
		mob.getNavigation().stop();
	else
		mob.getNavigation().moveTo(*target, speed);
	mob.getLookControl().setLookAt(*target, 30.0f, 30.0f);
	if (--attackTime == 0)
	{
		if (dist > static_cast<double>(attackRadiusSqr) || !canSee)
			return;
		float power = Mth::sqrt(dist) / attackRadius;
		float clamped = power;
		if (power < 0.1f)
			clamped = 0.1f;
		if (clamped > 1.0f)
			clamped = 1.0f;
		rangedAttackMob.performRangedAttack(*target, clamped);
		attackTime = Mth::floor(power * (attackIntervalMax - attackIntervalMin) + attackIntervalMin);
	}
	else if (attackTime < 0)
	{
		float power = Mth::sqrt(dist) / attackRadius;
		attackTime = Mth::floor(power * (attackIntervalMax - attackIntervalMin) + attackIntervalMin);
	}
}

MoveTowardsTargetGoal::MoveTowardsTargetGoal(PathfinderMob &mob, float speed, float within) : mob(mob), speed(speed), within(within)
{
	setFlags(1);
}

bool MoveTowardsTargetGoal::canUse()
{
	target = mob.getAttackTarget();
	if (target == nullptr)
		return false;
	if (target->distanceToSqr(mob) > static_cast<double>(within * within))
		return false;
	Vec3 pos(0.0, 0.0, 0.0);
	if (!RandomPos::getPosTowards(mob, 16, 7, Vec3(target->x, target->y, target->z), pos))
		return false;
	wantedX = pos.x;
	wantedY = pos.y;
	wantedZ = pos.z;
	return true;
}

bool MoveTowardsTargetGoal::canContinueToUse()
{
	return !mob.getNavigation().isDone() && target->isAlive() && target->distanceToSqr(mob) < static_cast<double>(within * within);
}

void MoveTowardsTargetGoal::stop()
{
	target = nullptr;
}

void MoveTowardsTargetGoal::start()
{
	mob.getNavigation().moveTo(wantedX, wantedY, wantedZ, speed);
}

SitGoal::SitGoal(TamableAnimal &mob) : mob(mob)
{
	setFlags(5);
}

bool SitGoal::canUse()
{
	if (!mob.isTame() || mob.isInWater() || !mob.onGround)
		return false;
	std::shared_ptr<Mob> owner = mob.getOwner();
	if (owner == nullptr)
		return true;
	if (mob.distanceToSqr(*owner) < 144.0 && owner->getLastHurtByMob() != nullptr)
		return false;
	return orderedToSit;
}

void SitGoal::start()
{
	mob.getNavigation().stop();
	mob.setSitting(true);
}

void SitGoal::stop()
{
	mob.setSitting(false);
}

FollowOwnerGoal::FollowOwnerGoal(TamableAnimal &tamable, float speed, float startDistance, float stopDistance)
	: tamable(tamable), speed(speed), stopDistance(stopDistance), startDistance(startDistance)
{
	setFlags(3);
}

bool FollowOwnerGoal::canUse()
{
	std::shared_ptr<Mob> candidate = tamable.getOwner();
	if (candidate == nullptr || tamable.isSitting())
		return false;
	if (tamable.distanceToSqr(*candidate) < static_cast<double>(startDistance * startDistance))
		return false;
	owner = candidate;
	return true;
}

bool FollowOwnerGoal::canContinueToUse()
{
	return !tamable.getNavigation().isDone() && tamable.distanceToSqr(*owner) > static_cast<double>(stopDistance * stopDistance) && !tamable.isSitting();
}

void FollowOwnerGoal::start()
{
	timeToRecalcPath = 0;
	oldCanFloat = tamable.getNavigation().getCanFloat();
	tamable.getNavigation().setCanFloat(false);
}

void FollowOwnerGoal::stop()
{
	owner = nullptr;
	tamable.getNavigation().stop();
	tamable.getNavigation().setCanFloat(oldCanFloat);
}

void FollowOwnerGoal::tick()
{
	tamable.getLookControl().setLookAt(*owner, 10.0f, static_cast<float>(tamable.getMaxHeadXRot()));
	if (tamable.isSitting() || --timeToRecalcPath > 0)
		return;
	timeToRecalcPath = 10;
	if (tamable.getNavigation().moveTo(*owner, speed))
		return;
	if (tamable.distanceToSqr(*owner) < 144.0)
		return;
	// too far to walk: jump next to the owner
	int_t sx = Mth::floor(owner->x) - 2;
	int_t sz = Mth::floor(owner->z) - 2;
	int_t y = Mth::floor(owner->bb.y0);
	for (int_t dx = 0; dx <= 4; ++dx)
		for (int_t dz = 0; dz <= 4; ++dz)
			if ((dx < 1 || dz < 1 || dx > 3 || dz > 3) && tamable.level.isTopSolidBlocking(sx + dx, y - 1, sz + dz)
				&& !tamable.level.isSolidTile(sx + dx, y, sz + dz) && !tamable.level.isSolidTile(sx + dx, y + 1, sz + dz))
			{
				tamable.moveTo(sx + dx + 0.5f, y, sz + dz + 0.5f, tamable.yRot, tamable.xRot);
				tamable.getNavigation().stop();
				return;
			}
}

BegGoal::BegGoal(Wolf &wolf, float lookDistance) : wolf(wolf), lookDistance(lookDistance)
{
	setFlags(2);
}

bool BegGoal::canUse()
{
	player = wolf.level.getNearestPlayer(wolf, lookDistance);
	return player != nullptr && playerHoldingInteresting(*player);
}

bool BegGoal::canContinueToUse()
{
	if (!player->isAlive())
		return false;
	if (wolf.distanceToSqr(*player) > static_cast<double>(lookDistance * lookDistance))
		return false;
	return lookTime > 0 && playerHoldingInteresting(*player);
}

void BegGoal::start()
{
	wolf.setIsInterested(true);
	lookTime = 40 + wolf.getRandom().nextInt(40);
}

void BegGoal::stop()
{
	wolf.setIsInterested(false);
	player = nullptr;
}

void BegGoal::tick()
{
	wolf.getLookControl().setLookAt(player->x, player->y + player->getHeadHeight(), player->z, 10.0f, static_cast<float>(wolf.getMaxHeadXRot()));
	--lookTime;
}

bool BegGoal::playerHoldingInteresting(Player &player)
{
	ItemInstance *held = player.inventory.getSelected();
	if (held == nullptr || held->isEmpty())
		return false;
	if (!wolf.isTame() && held->itemID == Items::bone->getShiftedIndex())
		return true;
	return wolf.isFood(*held);
}

RestrictSunGoal::RestrictSunGoal(PathfinderMob &mob) : mob(mob)
{
}

bool RestrictSunGoal::canUse()
{
	return mob.level.isDay();
}

void RestrictSunGoal::start()
{
	mob.getNavigation().setAvoidSun(true);
}

void RestrictSunGoal::stop()
{
	mob.getNavigation().setAvoidSun(false);
}

FleeSunGoal::FleeSunGoal(PathfinderMob &mob, float speed) : mob(mob), speed(speed)
{
	setFlags(1);
}

bool FleeSunGoal::canUse()
{
	if (!mob.level.isDay() || mob.onFire <= 0)
		return false;
	if (!mob.level.canSeeSky(Mth::floor(mob.x), static_cast<int_t>(mob.bb.y0), Mth::floor(mob.z)))
		return false;
	return findShade(wantedX, wantedY, wantedZ);
}

bool FleeSunGoal::canContinueToUse()
{
	return !mob.getNavigation().isDone();
}

void FleeSunGoal::start()
{
	mob.getNavigation().moveTo(wantedX, wantedY, wantedZ, speed);
}

bool FleeSunGoal::findShade(double &outX, double &outY, double &outZ)
{
	Random &random = mob.getRandom();
	for (int_t i = 0; i < 10; ++i)
	{
		int_t x = Mth::floor(mob.x + random.nextInt(20) - 10.0);
		int_t y = Mth::floor(mob.bb.y0 + random.nextInt(6) - 3.0);
		int_t z = Mth::floor(mob.z + random.nextInt(20) - 10.0);
		if (!mob.level.canSeeSky(x, y, z) && mob.getWalkTargetValue(x, y, z) < 0.0f)
		{
			outX = x;
			outY = y;
			outZ = z;
			return true;
		}
	}
	return false;
}
