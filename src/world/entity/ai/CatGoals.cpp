#include "world/entity/ai/CatGoals.h"
#include "world/level/tile/BedTile.h"
#include "world/level/tile/FurnaceTile.h"
#include "world/level/tile/ChestTile.h"

#include <algorithm>

#include "world/entity/ai/CombatGoals.h"
#include "world/entity/ai/Controls.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/animal/Ocelot.h"
#include "world/level/Level.h"
#include "world/level/tile/Tile.h"
#include "world/level/tile/entity/ChestTileEntity.h"

OcelotSitOnTileGoal::OcelotSitOnTileGoal(Ocelot &ocelot, float speed) : ocelot(ocelot), speed(speed)
{
	setFlags(5);
}

bool OcelotSitOnTileGoal::canUse()
{
	return ocelot.isTame() && !ocelot.isSitting() && ocelot.getRandom().nextDouble() <= 0.0065f && findNearestTile();
}

bool OcelotSitOnTileGoal::canContinueToUse()
{
	return tick_ <= maxTicks && sitTicks <= 60 && isValidTarget(ocelot.level, tileX, tileY, tileZ);
}

void OcelotSitOnTileGoal::start()
{
	ocelot.getNavigation().moveTo(static_cast<float>(tileX) + 0.5, tileY + 1, static_cast<float>(tileZ) + 0.5, speed);
	tick_ = 0;
	sitTicks = 0;
	maxTicks = ocelot.getRandom().nextInt(ocelot.getRandom().nextInt(1200) + 1200) + 1200;
	ocelot.getSitGoal().wantToSit(false);
}

void OcelotSitOnTileGoal::stop()
{
	ocelot.setSitting(false);
}

void OcelotSitOnTileGoal::tick()
{
	++tick_;
	ocelot.getSitGoal().wantToSit(false);
	if (ocelot.distanceToSqr(tileX, tileY + 1, tileZ) > 1.0)
	{
		ocelot.setSitting(false);
		ocelot.getNavigation().moveTo(static_cast<float>(tileX) + 0.5, tileY + 1, static_cast<float>(tileZ) + 0.5, speed);
		++sitTicks;
	}
	else if (!ocelot.isSitting())
		ocelot.setSitting(true);
	else
		--sitTicks;
}

bool OcelotSitOnTileGoal::findNearestTile()
{
	int_t y = static_cast<int_t>(ocelot.y);
	double best = 2.147483647E9;
	for (int_t x = static_cast<int_t>(ocelot.x) - 8; static_cast<double>(x) < ocelot.x + 8.0; ++x)
		for (int_t z = static_cast<int_t>(ocelot.z) - 8; static_cast<double>(z) < ocelot.z + 8.0; ++z)
			if (isValidTarget(ocelot.level, x, y, z) && ocelot.level.isEmptyTile(x, y + 1, z))
			{
				double dist = ocelot.distanceToSqr(x, y, z);
				if (dist < best)
				{
					tileX = x;
					tileY = y;
					tileZ = z;
					best = dist;
				}
			}
	return best < 2.147483647E9;
}

bool OcelotSitOnTileGoal::isValidTarget(Level &level, int_t x, int_t y, int_t z)
{
	int_t tile = level.getTile(x, y, z);
	int_t data = level.getData(x, y, z);
	if (tile == Tile::chest.id)
	{
		auto chest = std::dynamic_pointer_cast<ChestTileEntity>(level.getTileEntity(x, y, z));
		return chest != nullptr && chest->openCount < 1;
	}
	if (tile == Tile::furnaceLit.id)
		return true;
	// BedBlock.isHeadOfBed: bit 8 marks the head, the cat takes the foot
	return tile == Tile::bed.id && (data & 8) == 0;
}

OcelotAttackGoal::OcelotAttackGoal(Mob &mob) : mob(mob)
{
	setFlags(3);
}

bool OcelotAttackGoal::canUse()
{
	std::shared_ptr<Mob> candidate = mob.getAttackTarget();
	if (candidate == nullptr)
		return false;
	target = candidate;
	return true;
}

bool OcelotAttackGoal::canContinueToUse()
{
	if (!target->isAlive())
		return false;
	if (mob.distanceToSqr(*target) > 225.0)
		return false;
	return !mob.getNavigation().isDone() || canUse();
}

void OcelotAttackGoal::stop()
{
	target = nullptr;
	mob.getNavigation().stop();
}

void OcelotAttackGoal::tick()
{
	mob.getLookControl().setLookAt(*target, 30.0f, 30.0f);
	double meleeRange = static_cast<double>(mob.bbWidth * 2.0f * mob.bbWidth * 2.0f);
	double dist = mob.distanceToSqr(target->x, target->bb.y0, target->z);
	float speed = 0.23f;
	if (dist > meleeRange && dist < 16.0)
		speed = 0.4f;
	else if (dist < 225.0)
		speed = 0.18f;
	mob.getNavigation().moveTo(*target, speed);
	attackTime = std::max<int_t>(attackTime - 1, 0);
	if (dist <= meleeRange && attackTime <= 0)
	{
		attackTime = 20;
		mob.doHurtTarget(*target);
	}
}
