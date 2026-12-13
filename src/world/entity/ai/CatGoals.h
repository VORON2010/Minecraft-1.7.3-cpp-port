#pragma once

#include <memory>

#include "world/entity/ai/Goal.h"
#include "java/Type.h"

class Level;
class Mob;
class Ocelot;

// 1.5.2 OcelotSitOnBlockGoal: a tamed cat walks to a closed chest, a lit furnace or a bed foot and sits there
class OcelotSitOnTileGoal : public Goal
{
	Ocelot &ocelot;
	float speed;
	int_t tick_ = 0;
	int_t sitTicks = 0;
	int_t maxTicks = 0;
	int_t tileX = 0, tileY = 0, tileZ = 0;

	bool findNearestTile();
	bool isValidTarget(Level &level, int_t x, int_t y, int_t z);

public:
	OcelotSitOnTileGoal(Ocelot &ocelot, float speed);
	bool canUse() override;
	bool canContinueToUse() override;
	void start() override;
	void stop() override;
	void tick() override;
};

// 1.5.2 AttackGoal (Mojang OcelotAttackGoal): sneaks up, sprints the last stretch
class OcelotAttackGoal : public Goal
{
	Mob &mob;
	std::shared_ptr<Mob> target;
	int_t attackTime = 0;

public:
	explicit OcelotAttackGoal(Mob &mob);
	bool canUse() override;
	bool canContinueToUse() override;
	void stop() override;
	void tick() override;
};
