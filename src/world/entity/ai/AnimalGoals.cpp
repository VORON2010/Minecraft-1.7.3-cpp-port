#include "world/entity/ai/AnimalGoals.h"
#include "world/item/Item.h"
#include "world/level/tile/DirtTile.h"
#include "world/level/tile/GrassTile.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <typeinfo>

#include "util/Mth.h"
#include "world/entity/PathfinderMob.h"
#include "world/entity/ai/Controls.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/ai/RandomPos.h"
#include "world/entity/animal/Animal.h"
#include "world/entity/item/ExperienceOrb.h"
#include "world/entity/player/Player.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/level/tile/SlabTile.h"
#include "world/level/tile/TallGrassTile.h"
#include "world/level/tile/Tile.h"
#include "world/phys/AABB.h"
#include "world/phys/Vec3.h"

namespace
{
	// World.getEntitiesOfType(animal.getClass(), box)
	std::vector<std::shared_ptr<Animal>> sameKind(Animal &animal, double xz, double y)
	{
		std::vector<std::shared_ptr<Animal>> found;
		AABB *area = animal.bb.grow(xz, y, xz);
		for (const auto &entity : animal.level.getEntities(&animal, *area))
		{
			auto other = std::dynamic_pointer_cast<Animal>(entity);
			if (other != nullptr && typeid(*other) == typeid(animal))
				found.push_back(other);
		}
		return found;
	}

	void heart(Animal &animal, double xa, double ya, double za)
	{
		animal.level.addParticle(u"heart",
			animal.x + animal.getRandom().nextFloat() * animal.bbWidth * 2.0f - animal.bbWidth,
			animal.y + 0.5 + animal.getRandom().nextFloat() * animal.bbHeight,
			animal.z + animal.getRandom().nextFloat() * animal.bbWidth * 2.0f - animal.bbWidth,
			xa, ya, za);
	}
}

PanicGoal::PanicGoal(PathfinderMob &mob, float speed) : mob(mob), speed(speed)
{
	setFlags(1);
}

bool PanicGoal::canUse()
{
	if (mob.getLastHurtByMob() == nullptr && !mob.isOnFire())
		return false;
	Vec3 pos(0.0, 0.0, 0.0);
	if (!RandomPos::getPos(mob, 5, 4, pos))
		return false;
	wantedX = pos.x;
	wantedY = pos.y;
	wantedZ = pos.z;
	return true;
}

void PanicGoal::start()
{
	mob.getNavigation().moveTo(wantedX, wantedY, wantedZ, speed);
}

bool PanicGoal::canContinueToUse()
{
	return !mob.getNavigation().isDone();
}

BreedGoal::BreedGoal(Animal &animal, float speed) : animal(animal), speed(speed)
{
	setFlags(3);
}

bool BreedGoal::canUse()
{
	if (!animal.isInLove())
		return false;
	partner = getFreePartner();
	return partner != nullptr;
}

bool BreedGoal::canContinueToUse()
{
	return partner->isAlive() && partner->isInLove() && loveTime < 60;
}

void BreedGoal::stop()
{
	partner = nullptr;
	loveTime = 0;
}

void BreedGoal::tick()
{
	animal.getLookControl().setLookAt(*partner, 10.0f, static_cast<float>(animal.getMaxHeadXRot()));
	animal.getNavigation().moveTo(*partner, speed);
	++loveTime;
	if (loveTime >= 60 && animal.distanceToSqr(*partner) < 9.0)
		breed();
}

std::shared_ptr<Animal> BreedGoal::getFreePartner()
{
	double best = DBL_MAX;
	std::shared_ptr<Animal> result;
	for (const auto &other : sameKind(animal, 8.0, 8.0))
		if (animal.canBreedWith(*other) && animal.distanceToSqr(*other) < best)
		{
			result = other;
			best = animal.distanceToSqr(*other);
		}
	return result;
}

void BreedGoal::breed()
{
	std::shared_ptr<Animal> child = animal.getBreedOffspring(*partner);
	if (child == nullptr)
		return;
	animal.setAge(6000);
	partner->setAge(6000);
	animal.resetLove();
	partner->resetLove();
	child->setAge(-24000);
	child->moveTo(animal.x, animal.y, animal.z, 0.0f, 0.0f);
	animal.level.addEntity(child);
	for (int_t i = 0; i < 7; ++i)
	{
		double xa = animal.getRandom().nextGaussian() * 0.02;
		double ya = animal.getRandom().nextGaussian() * 0.02;
		double za = animal.getRandom().nextGaussian() * 0.02;
		heart(animal, xa, ya, za);
	}
	animal.level.addEntity(std::make_shared<ExperienceOrb>(animal.level, animal.x, animal.y, animal.z, animal.getRandom().nextInt(7) + 1));
}

TemptGoal::TemptGoal(PathfinderMob &mob, float speed, int_t itemId, bool canScare) : mob(mob), speed(speed), itemId(itemId), canScare(canScare)
{
	setFlags(3);
}

bool TemptGoal::canUse()
{
	if (calmDown > 0)
	{
		--calmDown;
		return false;
	}
	player = mob.level.getNearestPlayer(mob, 10.0);
	if (player == nullptr)
		return false;
	ItemInstance *held = player->inventory.getSelected();
	return held != nullptr && !held->isEmpty() && held->itemID == itemId;
}

bool TemptGoal::canContinueToUse()
{
	if (canScare)
	{
		if (mob.distanceToSqr(*player) < 36.0)
		{
			if (player->distanceToSqr(px, py, pz) > 0.010000000000000002)
				return false;
			if (std::fabs(player->xRot - pRotX) > 5.0 || std::fabs(player->yRot - pRotY) > 5.0)
				return false;
		}
		else
		{
			px = player->x;
			py = player->y;
			pz = player->z;
		}
		pRotX = player->xRot;
		pRotY = player->yRot;
	}
	return canUse();
}

void TemptGoal::start()
{
	px = player->x;
	py = player->y;
	pz = player->z;
	running = true;
	oldCanFloat = mob.getNavigation().getCanFloat();
	mob.getNavigation().setCanFloat(false);
}

void TemptGoal::stop()
{
	player = nullptr;
	mob.getNavigation().stop();
	calmDown = 100;
	running = false;
	mob.getNavigation().setCanFloat(oldCanFloat);
}

void TemptGoal::tick()
{
	mob.getLookControl().setLookAt(*player, 30.0f, static_cast<float>(mob.getMaxHeadXRot()));
	if (mob.distanceToSqr(*player) < 6.25)
		mob.getNavigation().stop();
	else
		mob.getNavigation().moveTo(*player, speed);
}

FollowParentGoal::FollowParentGoal(Animal &animal, float speed) : animal(animal), speed(speed)
{
}

bool FollowParentGoal::canUse()
{
	if (animal.getAge() >= 0)
		return false;
	std::shared_ptr<Animal> closest;
	double best = DBL_MAX;
	for (const auto &other : sameKind(animal, 8.0, 4.0))
	{
		if (other->getAge() < 0)
			continue;
		double dist = animal.distanceToSqr(*other);
		if (!(dist > best))
		{
			best = dist;
			closest = other;
		}
	}
	if (closest == nullptr || best < 9.0)
		return false;
	parent = closest;
	return true;
}

bool FollowParentGoal::canContinueToUse()
{
	if (!parent->isAlive())
		return false;
	double dist = animal.distanceToSqr(*parent);
	return !(dist < 9.0) && !(dist > 256.0);
}

void FollowParentGoal::start()
{
	timeToRecalcPath = 0;
}

void FollowParentGoal::stop()
{
	parent = nullptr;
}

void FollowParentGoal::tick()
{
	if (--timeToRecalcPath <= 0)
	{
		timeToRecalcPath = 10;
		animal.getNavigation().moveTo(*parent, speed);
	}
}

RandomLookAroundGoal::RandomLookAroundGoal(Mob &mob) : mob(mob)
{
	setFlags(3);
}

bool RandomLookAroundGoal::canUse()
{
	return mob.getRandom().nextFloat() < 0.02f;
}

bool RandomLookAroundGoal::canContinueToUse()
{
	return lookTime >= 0;
}

void RandomLookAroundGoal::start()
{
	double angle = 6.283185307179586 * mob.getRandom().nextDouble();
	relX = std::cos(angle);
	relZ = std::sin(angle);
	lookTime = 20 + mob.getRandom().nextInt(20);
}

void RandomLookAroundGoal::tick()
{
	--lookTime;
	mob.getLookControl().setLookAt(mob.x + relX, mob.y + mob.getHeadHeight(), mob.z + relZ, 10.0f, static_cast<float>(mob.getMaxHeadXRot()));
}

EatTileGoal::EatTileGoal(Mob &mob) : mob(mob)
{
	setFlags(7);
}

bool EatTileGoal::canUse()
{
	if (mob.getRandom().nextInt(mob.isBaby() ? 50 : 1000) != 0)
		return false;
	int_t x = Mth::floor(mob.x);
	int_t y = Mth::floor(mob.y);
	int_t z = Mth::floor(mob.z);
	if (mob.level.getTile(x, y, z) == Tile::tallGrass.id && mob.level.getData(x, y, z) == 1)
		return true;
	return mob.level.getTile(x, y - 1, z) == Tile::grass.id;
}

void EatTileGoal::start()
{
	eatAnimationTick = 40;
	// World.doEntityEvent(mob, 10): the head goes down on the client
	mob.handleEntityEvent(10);
	mob.getNavigation().stop();
}

void EatTileGoal::stop()
{
	eatAnimationTick = 0;
}

bool EatTileGoal::canContinueToUse()
{
	return eatAnimationTick > 0;
}

void EatTileGoal::tick()
{
	eatAnimationTick = std::max<int_t>(0, eatAnimationTick - 1);
	if (eatAnimationTick != 4)
		return;
	int_t x = Mth::floor(mob.x);
	int_t y = Mth::floor(mob.y);
	int_t z = Mth::floor(mob.z);
	if (mob.level.getTile(x, y, z) == Tile::tallGrass.id)
	{
		mob.level.levelEvent(2001, x, y, z, Tile::tallGrass.id + (mob.level.getData(x, y, z) << 12));
		mob.level.setTile(x, y, z, 0);
		mob.ate();
	}
	else if (mob.level.getTile(x, y - 1, z) == Tile::grass.id)
	{
		mob.level.levelEvent(2001, x, y - 1, z, Tile::grass.id);
		mob.level.setTileAndData(x, y - 1, z, Tile::dirt.id, 0);
		mob.ate();
	}
}

ControlledByPlayerGoal::ControlledByPlayerGoal(Mob &mob, float maxSpeed) : mob(mob), maxSpeed(maxSpeed)
{
	setFlags(7);
}

void ControlledByPlayerGoal::start()
{
	speed = 0.0f;
}

void ControlledByPlayerGoal::stop()
{
	boosting = false;
	speed = 0.0f;
}

bool ControlledByPlayerGoal::canUse()
{
	return mob.isAlive() && mob.rider != nullptr && dynamic_cast<Player *>(mob.rider.get()) != nullptr && (boosting || mob.canBeControlledByRider());
}

void ControlledByPlayerGoal::tick()
{
	Player &player = static_cast<Player &>(*mob.rider);
	PathfinderMob &pathfinder = static_cast<PathfinderMob &>(mob);
	float turn = Mth::wrapDegrees(player.yRot - mob.yRot) * 0.5f;
	if (turn > 5.0f)
		turn = 5.0f;
	if (turn < -5.0f)
		turn = -5.0f;
	mob.yRot = Mth::wrapDegrees(mob.yRot + turn);
	if (speed < maxSpeed)
		speed += (maxSpeed - speed) * 0.01f;
	if (speed > maxSpeed)
		speed = maxSpeed;
	int_t x = Mth::floor(mob.x);
	int_t y = Mth::floor(mob.y);
	int_t z = Mth::floor(mob.z);
	float moveSpeed = speed;
	if (boosting)
	{
		if (boostTime++ > boostTimeTotal)
			boosting = false;
		moveSpeed += moveSpeed * 1.15f * Mth::sin(static_cast<float>(boostTime) / boostTimeTotal * Mth::PI);
	}
	float friction = 0.91f;
	if (mob.onGround)
	{
		friction = 0.54600006f;
		int_t below = mob.level.getTile(Mth::floor(static_cast<float>(x)), Mth::floor(static_cast<float>(y)) - 1, Mth::floor(static_cast<float>(z)));
		if (below > 0 && Tile::tiles[below] != nullptr)
			friction = Tile::tiles[below]->friction * 0.91f;
	}
	float frictionScale = 0.16277136f / (friction * friction * friction);
	float sinRot = Mth::sin(pathfinder.yRot * Mth::PI / 180.0f);
	float cosRot = Mth::cos(pathfinder.yRot * Mth::PI / 180.0f);
	float accel = pathfinder.getSpeed() * frictionScale;
	float scale = std::max(moveSpeed, 1.0f);
	scale = accel / scale;
	float step = moveSpeed * scale;
	float dx = -(step * sinRot);
	float dz = step * cosRot;
	if (std::fabs(dx) > std::fabs(dz))
	{
		if (dx < 0.0f)
			dx -= mob.bbWidth / 2.0f;
		if (dx > 0.0f)
			dx += mob.bbWidth / 2.0f;
		dz = 0.0f;
	}
	else
	{
		dx = 0.0f;
		if (dz < 0.0f)
			dz -= mob.bbWidth / 2.0f;
		if (dz > 0.0f)
			dz += mob.bbWidth / 2.0f;
	}
	int_t nx = Mth::floor(mob.x + dx);
	int_t nz = Mth::floor(mob.z + dz);
	Node size(Mth::floor(mob.bbWidth + 1.0f), Mth::floor(mob.bbHeight + player.bbHeight + 1.0f), Mth::floor(mob.bbWidth + 1.0f));
	if (x != nx || z != nz)
	{
		int_t here = mob.level.getTile(x, y, z);
		int_t under = mob.level.getTile(x, y - 1, z);
		bool onStep = isStairsOrSlab(here) || (Tile::tiles[here] == nullptr && isStairsOrSlab(under));
		if (!onStep && NodePathFinder::isFree(mob, nx, y, nz, size, false, false, true) == 0
			&& NodePathFinder::isFree(mob, x, y + 1, z, size, false, false, true) == 1
			&& NodePathFinder::isFree(mob, nx, y + 1, nz, size, false, false, true) == 1)
			pathfinder.getJumpControl().jumpOnce();
	}
	if (!player.abilities.instabuild && speed >= maxSpeed * 0.5f && mob.getRandom().nextFloat() < 0.006f && !boosting)
	{
		ItemInstance *held = player.inventory.getSelected();
		if (held != nullptr && !held->isEmpty() && held->itemID == Items::carrotOnAStick->getShiftedIndex())
		{
			held->damageItem(1, player);
			if (held->stackSize == 0)
			{
				ItemInstance rod(Items::fishingRod->getShiftedIndex(), 1, 0);
				rod.copyTagFrom(*held);
				player.inventory.setItem(player.inventory.currentItem, rod);
			}
		}
	}
	mob.travel(0.0f, moveSpeed);
}

bool ControlledByPlayerGoal::isStairsOrSlab(int_t tile) const
{
	return tile > 0 && Tile::tiles[tile] != nullptr
		&& (Tile::tiles[tile]->getRenderShape() == Tile::SHAPE_STAIRS || dynamic_cast<SlabTile *>(Tile::tiles[tile]) != nullptr);
}

void ControlledByPlayerGoal::boost()
{
	boosting = true;
	boostTime = 0;
	boostTimeTotal = mob.getRandom().nextInt(841) + 140;
}

bool ControlledByPlayerGoal::canBoost() const
{
	return !boosting && speed > maxSpeed * 0.3f;
}
