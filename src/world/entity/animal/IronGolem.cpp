#include "world/entity/animal/IronGolem.h"
#include "world/level/tile/FlowerTile.h"

#include "nbt/CompoundTag.h"
#include "util/Mth.h"
#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/ai/CombatGoals.h"
#include "world/entity/ai/GolemGoals.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/monster/Ghast.h"
#include "world/entity/monster/Monster.h"
#include "world/entity/monster/Slime.h"
#include "world/entity/player/Player.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/level/tile/Tile.h"
#include "world/village/Village.h"

namespace
{
	// 1.5.2 Monster.FILTER: everything that implements the Monster interface
	bool isEnemy(Entity &entity)
	{
		return dynamic_cast<Monster *>(&entity) != nullptr || dynamic_cast<Slime *>(&entity) != nullptr || dynamic_cast<Ghast *>(&entity) != nullptr;
	}
}

IronGolem::IronGolem(Level &level) : PathfinderMob(level)
{
	dataWatcher.addObject(16, static_cast<byte_t>(0));
	textureName = u"/mob/villager_golem.png";
	setSize(1.4f, 2.9f);
	health = getMaxHealth();
	getNavigation().setCanFloat(true);
	goalSelector->addGoal(1, std::make_unique<MeleeAttackGoal>(*this, 0.25f, true));
	goalSelector->addGoal(2, std::make_unique<MoveTowardsTargetGoal>(*this, 0.22f, 32.0f));
	goalSelector->addGoal(3, std::make_unique<MoveThroughVillageGoal>(*this, 0.16f, true));
	goalSelector->addGoal(4, std::make_unique<MoveTowardsRestrictionGoal>(*this, 0.16f));
	goalSelector->addGoal(5, std::make_unique<OfferFlowerGoal>(*this));
	goalSelector->addGoal(6, std::make_unique<RandomStrollGoal>(*this, 0.16f));
	goalSelector->addGoal(7, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 6.0f));
	goalSelector->addGoal(8, std::make_unique<RandomLookAroundGoal>(*this));
	targetSelector->addGoal(1, std::make_unique<DefendVillageTargetGoal>(*this));
	targetSelector->addGoal(2, std::make_unique<HurtByTargetGoal>(*this, false));
	targetSelector->addGoal(3, std::make_unique<NearestAttackableTargetGoal>(*this, isEnemy, false, 16.0f, 0, false, true));
}

void IronGolem::serverAiMobStep()
{
	if (--villageUpdateTime <= 0)
	{
		villageUpdateTime = 70 + random.nextInt(50);
		village = level.getVillages().getClosestVillage(Mth::floor(x), Mth::floor(y), Mth::floor(z), 32);
		if (village == nullptr)
			clearRestriction();
		else
		{
			const TilePos &center = village->getCenter();
			restrictTo(center.x, center.y, center.z, static_cast<int_t>(village->getRadius() * 0.6f));
		}
	}
	PathfinderMob::serverAiMobStep();
}

void IronGolem::doPush(Entity &entity)
{
	if (isEnemy(entity) && random.nextInt(20) == 0)
		if (auto target = std::dynamic_pointer_cast<Mob>(level.getEntityRef(entity)))
			setAttackTarget(target);
	PathfinderMob::doPush(entity);
}

void IronGolem::aiStep()
{
	PathfinderMob::aiStep();
	if (attackAnimationTick > 0)
		--attackAnimationTick;
	if (offerFlowerTick > 0)
		--offerFlowerTick;
	if (xd * xd + zd * zd > 2.5000003E-7f && random.nextInt(5) == 0)
	{
		int_t tx = Mth::floor(x);
		int_t ty = Mth::floor(y - 0.2f - heightOffset);
		int_t tz = Mth::floor(z);
		int_t tile = level.getTile(tx, ty, tz);
		if (tile > 0)
			level.addParticle(u"tilecrack_" + String::toString(tile) + u"_" + String::toString(level.getData(tx, ty, tz)),
				x + (random.nextFloat() - 0.5) * bbWidth, bb.y0 + 0.1, z + (random.nextFloat() - 0.5) * bbWidth,
				4.0 * (random.nextFloat() - 0.5), 0.5, (random.nextFloat() - 0.5) * 4.0);
	}
}

bool IronGolem::canAttackType(Entity &target)
{
	if (isPlayerCreated() && dynamic_cast<Player *>(&target) != nullptr)
		return false;
	return PathfinderMob::canAttackType(target);
}

void IronGolem::addAdditionalSaveData(CompoundTag &tag)
{
	PathfinderMob::addAdditionalSaveData(tag);
	tag.putBoolean(u"PlayerCreated", isPlayerCreated());
}

void IronGolem::readAdditionalSaveData(CompoundTag &tag)
{
	PathfinderMob::readAdditionalSaveData(tag);
	setPlayerCreated(tag.getBoolean(u"PlayerCreated"));
}

bool IronGolem::doHurtTarget(Entity &target)
{
	attackAnimationTick = 10;
	bool hurt = target.hurt(this, 7 + random.nextInt(15));
	if (hurt)
		target.yd += 0.4f;
	level.playSoundAtEntity(*this, u"mob.irongolem.throw", 1.0f, 1.0f);
	return hurt;
}

void IronGolem::handleEntityEvent(byte_t event)
{
	if (event == 4)
	{
		attackAnimationTick = 10;
		level.playSoundAtEntity(*this, u"mob.irongolem.throw", 1.0f, 1.0f);
	}
	else if (event == 11)
		offerFlowerTick = 400;
	else
		PathfinderMob::handleEntityEvent(event);
}

void IronGolem::offerFlower(bool offer)
{
	offerFlowerTick = offer ? 400 : 0;
}

void IronGolem::playStepSound(int_t x, int_t y, int_t z, int_t tile)
{
	(void)x;
	(void)y;
	(void)z;
	(void)tile;
	level.playSoundAtEntity(*this, u"mob.irongolem.walk", 1.0f, 1.0f);
}

void IronGolem::dropDeathLoot()
{
	int_t roses = random.nextInt(3);
	for (int_t i = 0; i < roses; ++i)
		spawnAtLocation(ItemInstance(Tile::rose.id, 1, 0), 0.0f);
	int_t ingots = 3 + random.nextInt(3);
	for (int_t i = 0; i < ingots; ++i)
		spawnAtLocation(ItemInstance(Items::ingotIron->getShiftedIndex(), 1, 0), 0.0f);
}

bool IronGolem::isPlayerCreated() const
{
	return (dataWatcher.getWatchableObjectByte(16) & 1) != 0;
}

void IronGolem::setPlayerCreated(bool created)
{
	byte_t flags = dataWatcher.getWatchableObjectByte(16);
	dataWatcher.updateObject(16, static_cast<byte_t>(created ? flags | 1 : flags & ~1));
}

void IronGolem::die(Entity *source)
{
	// a village remembers who killed its own golem
	if (!isPlayerCreated() && village != nullptr && lastHurtByPlayerTime > 0)
		if (auto *player = dynamic_cast<Player *>(getLastHurtByMob().get()))
			village->modifyStanding(player->name, -5);
	PathfinderMob::die(source);
}
