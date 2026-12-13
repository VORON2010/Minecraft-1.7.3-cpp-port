#pragma once

#include <functional>
#include <memory>

#include "world/entity/ai/Goal.h"
#include "java/Type.h"

class Entity;
class Mob;
class PathfinderMob;
class Player;
class NavPath;
class TamableAnimal;
class Wolf;

// 1.5.2 TrackTargetGoal (Mojang TargetGoal): keeps the target while it lives, is in range and seen
class TargetGoal : public Goal
{
protected:
	Mob &mob;
	float within;
	bool mustSee;

private:
	bool mustReach;
	int_t reachCache = 0;
	int_t reachCacheTime = 0;
	int_t unseenTicks = 0;

	bool canReach(Mob &target);

protected:
	bool canAttack(Mob *target, bool allowInvulnerable);

public:
	TargetGoal(Mob &mob, float within, bool mustSee, bool mustReach = false);
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
};

// 1.5.2 ActiveTargetGoal (Mojang NearestAttackableTargetGoal)
class NearestAttackableTargetGoal : public TargetGoal
{
public:
	using Selector = std::function<bool(Entity &)>;

protected:
	std::shared_ptr<Mob> target;
	Selector type;
	bool players;
	int_t randomInterval;

public:
	// players: the target class is the player; otherwise type picks the class (and the 1.5.2 EntityFilter)
	NearestAttackableTargetGoal(Mob &mob, Selector type, bool players, float within, int_t randomInterval, bool mustSee, bool mustReach = false);
	bool canUse() override;
	void start() override;
};

// 1.5.2 RevengeGoal (Mojang HurtByTargetGoal)
class HurtByTargetGoal : public TargetGoal
{
	bool alertSameType;
	std::weak_ptr<Mob> oldHurtByMob;

public:
	HurtByTargetGoal(Mob &mob, bool alertSameType);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
};

// 1.5.2 AttackWithOwnerGoal (Mojang OwnerHurtByTargetGoal): whoever hurts the owner
class OwnerHurtByTargetGoal : public TargetGoal
{
	TamableAnimal &tameAnimal;
	std::shared_ptr<Mob> ownerLastHurtBy;

public:
	explicit OwnerHurtByTargetGoal(TamableAnimal &tameAnimal);
	bool canUse() override;
	void start() override;
};

// 1.5.2 OwnerHurtGoal (Mojang OwnerHurtTargetGoal): whoever the owner hits
class OwnerHurtTargetGoal : public TargetGoal
{
	TamableAnimal &tameAnimal;
	std::shared_ptr<Mob> ownerLastHurt;

public:
	explicit OwnerHurtTargetGoal(TamableAnimal &tameAnimal);
	bool canUse() override;
	void start() override;
};

// 1.5.2 UntamedActiveTargetGoal (Mojang NonTameRandomTargetGoal)
class NonTameRandomTargetGoal : public NearestAttackableTargetGoal
{
	TamableAnimal &tamableMob;

public:
	NonTameRandomTargetGoal(TamableAnimal &mob, Selector type, float within, int_t randomInterval, bool mustSee);
	bool canUse() override;
};

// 1.5.2 MeleeAttackGoal
class MeleeAttackGoal : public Goal
{
	Mob &mob;
	std::shared_ptr<Mob> target;
	int_t attackTime = 0;
	float speed;
	bool trackTarget;
	std::shared_ptr<NavPath> path;
	std::function<bool(Entity &)> attackType;
	int_t timeToRecalcPath = 0;

public:
	MeleeAttackGoal(Mob &mob, float speed, bool trackTarget, std::function<bool(Entity &)> attackType = nullptr);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
};

// 1.5.2 PounceAtTargetGoal (Mojang LeapAtTargetGoal)
class LeapAtTargetGoal : public Goal
{
	Mob &mob;
	std::shared_ptr<Mob> target;
	float yd;

public:
	LeapAtTargetGoal(Mob &mob, float yd);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
};

// 1.5.2 RangedAttackMob
class RangedAttackMob
{
public:
	virtual ~RangedAttackMob() {}
	virtual void performRangedAttack(Mob &target, float power) = 0;
};

// 1.5.2 ProjectileAttackGoal (Mojang RangedAttackGoal)
class RangedAttackGoal : public Goal
{
	Mob &mob;
	RangedAttackMob &rangedAttackMob;
	std::shared_ptr<Mob> target;
	int_t attackTime = -1;
	float speed;
	int_t seeTime = 0;
	int_t attackIntervalMin;
	int_t attackIntervalMax;
	float attackRadius;
	float attackRadiusSqr;

public:
	RangedAttackGoal(Mob &mob, RangedAttackMob &ranged, float speed, int_t attackIntervalMin, int_t attackIntervalMax, float attackRadius);
	bool canUse() override;
	bool canContinueToUse() override;
	void stop() override;
	void tick() override;
};

// 1.5.2 GoToEntityTargetGoal (Mojang MoveTowardsTargetGoal)
class MoveTowardsTargetGoal : public Goal
{
	PathfinderMob &mob;
	std::shared_ptr<Mob> target;
	double wantedX = 0.0, wantedY = 0.0, wantedZ = 0.0;
	float speed;
	float within;

public:
	MoveTowardsTargetGoal(PathfinderMob &mob, float speed, float within);
	bool canUse() override;
	bool canContinueToUse() override;
	void stop() override;
	void start() override;
};

// 1.5.2 AvoidSunlightGoal (Mojang RestrictSunGoal): paths keep out of the sun by day
class RestrictSunGoal : public Goal
{
	PathfinderMob &mob;

public:
	explicit RestrictSunGoal(PathfinderMob &mob);
	bool canUse() override;
	void start() override;
	void stop() override;
};

// 1.5.2 EscapeSunlightGoal (Mojang FleeSunGoal): a burning undead runs for shade
class FleeSunGoal : public Goal
{
	PathfinderMob &mob;
	double wantedX = 0.0, wantedY = 0.0, wantedZ = 0.0;
	float speed;

	bool findShade(double &outX, double &outY, double &outZ);

public:
	FleeSunGoal(PathfinderMob &mob, float speed);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
};

// 1.5.2 SitGoal
class SitGoal : public Goal
{
	TamableAnimal &mob;
	bool orderedToSit = false;

public:
	explicit SitGoal(TamableAnimal &mob);
	bool canUse() override;
	void start() override;
	void stop() override;
	void wantToSit(bool value) { orderedToSit = value; }
};

// 1.5.2 FollowOwnerGoal
class FollowOwnerGoal : public Goal
{
	TamableAnimal &tamable;
	std::shared_ptr<Mob> owner;
	float speed;
	int_t timeToRecalcPath = 0;
	float stopDistance;
	float startDistance;
	bool oldCanFloat = false;

public:
	FollowOwnerGoal(TamableAnimal &tamable, float speed, float startDistance, float stopDistance);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
};

// 1.5.2 WolfBegGoal (Mojang BegGoal)
class BegGoal : public Goal
{
	Wolf &wolf;
	std::shared_ptr<Player> player;
	float lookDistance;
	int_t lookTime = 0;

	bool playerHoldingInteresting(Player &player);

public:
	BegGoal(Wolf &wolf, float lookDistance);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
};
