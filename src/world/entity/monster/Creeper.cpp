#include "world/entity/monster/Creeper.h"

#include "nbt/CompoundTag.h"
#include "world/entity/ai/CombatGoals.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/animal/Ocelot.h"
#include "world/entity/monster/Skeleton.h"
#include "world/entity/player/Player.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Explosion.h"
#include "world/level/Level.h"

namespace
{
	bool isPlayerEntity(Entity &entity) { return dynamic_cast<Player *>(&entity) != nullptr; }
	bool isOcelot(Entity &entity) { return dynamic_cast<Ocelot *>(&entity) != nullptr; }
}

Creeper::Creeper(Level &level) : Monster(level)
{
	dataWatcher.addObject(16, static_cast<byte_t>(-1));
	dataWatcher.addObject(17, static_cast<byte_t>(0));
	textureName = u"/mob/creeper.png";
	health = getMaxHealth();
	goalSelector->addGoal(1, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(2, std::make_unique<SwellGoal>(*this));
	goalSelector->addGoal(3, std::make_unique<AvoidEntityGoal>(*this, isOcelot, false, 6.0f, 0.25f, 0.3f));
	goalSelector->addGoal(4, std::make_unique<MeleeAttackGoal>(*this, 0.25f, false));
	goalSelector->addGoal(5, std::make_unique<RandomStrollGoal>(*this, 0.2f));
	goalSelector->addGoal(6, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 8.0f));
	goalSelector->addGoal(6, std::make_unique<RandomLookAroundGoal>(*this));
	targetSelector->addGoal(1, std::make_unique<NearestAttackableTargetGoal>(*this, isPlayerEntity, true, 16.0f, 0, true));
	targetSelector->addGoal(2, std::make_unique<HurtByTargetGoal>(*this, false));
}

int_t Creeper::getMaxFallDistance()
{
	return getAttackTarget() == nullptr ? 3 : 3 + (health - 1);
}

void Creeper::causeFallDamage(float distance)
{
	Monster::causeFallDamage(distance);
	swell = static_cast<int_t>(swell + distance * 1.5f);
	if (swell > maxSwell - 5)
		swell = maxSwell - 5;
}

void Creeper::tick()
{
	if (isAlive())
	{
		oldSwell = swell;
		int_t dir = getSwellDir();
		if (dir > 0 && swell == 0)
			level.playSoundAtEntity(*this, u"random.fuse", 1.0f, 0.5f);
		swell += dir;
		if (swell < 0)
			swell = 0;
		if (swell >= maxSwell)
		{
			swell = maxSwell;
			if (!level.isOnline)
			{
				float radius = static_cast<float>(isPowered() ? explosionRadius * 2 : explosionRadius);
				level.createExplosion(this, x, y, z, radius);
				remove();
			}
		}
	}
	Monster::tick();
}

float Creeper::getSwelling(float a) const
{
	return (oldSwell + (swell - oldSwell) * a) / static_cast<float>(maxSwell - 2);
}

bool Creeper::isPowered() const
{
	return dataWatcher.getWatchableObjectByte(17) == 1;
}

int_t Creeper::getSwellDir() const
{
	return dataWatcher.getWatchableObjectByte(16);
}

void Creeper::setSwellDir(int_t dir)
{
	dataWatcher.updateObject(16, static_cast<byte_t>(dir));
}

void Creeper::setPowered(bool powered)
{
	dataWatcher.updateObject(17, static_cast<byte_t>(powered ? 1 : 0));
}

void Creeper::onStruckByLightning(Entity &lightning)
{
	Monster::onStruckByLightning(lightning);
	dataWatcher.updateObject(17, static_cast<byte_t>(1));
}

void Creeper::die(Entity *source)
{
	Monster::die(source);
	// a creeper shot by a skeleton drops one of the 1.5.2 records (13 to wait)
	if (dynamic_cast<Skeleton *>(source) != nullptr)
	{
		int_t first = Items::record13->getShiftedIndex();
		int_t last = Items::recordWait->getShiftedIndex();
		spawnAtLocation(ItemInstance(first + random.nextInt(last - first + 1), 1, 0), 0.0f);
	}
}

void Creeper::addAdditionalSaveData(CompoundTag &tag)
{
	Monster::addAdditionalSaveData(tag);
	if (isPowered())
		tag.putBoolean(u"powered", true);
	tag.putShort(u"Fuse", static_cast<short_t>(maxSwell));
	tag.putByte(u"ExplosionRadius", static_cast<byte_t>(explosionRadius));
}

void Creeper::readAdditionalSaveData(CompoundTag &tag)
{
	Monster::readAdditionalSaveData(tag);
	dataWatcher.updateObject(17, static_cast<byte_t>(tag.getBoolean(u"powered") ? 1 : 0));
	if (tag.contains(u"Fuse"))
		maxSwell = tag.getShort(u"Fuse");
	if (tag.contains(u"ExplosionRadius"))
		explosionRadius = tag.getByte(u"ExplosionRadius");
}

jstring Creeper::getHurtSound()
{
	return u"mob.creeper.say";
}

jstring Creeper::getDeathSound()
{
	return u"mob.creeper.death";
}

int_t Creeper::getDeathLoot()
{
	return Items::gunpowder->getShiftedIndex();
}

SwellGoal::SwellGoal(Creeper &creeper) : creeper(creeper)
{
	setFlags(1);
}

bool SwellGoal::canUse()
{
	std::shared_ptr<Mob> target = creeper.getAttackTarget();
	return creeper.getSwellDir() > 0 || (target != nullptr && creeper.distanceToSqr(*target) < 9.0);
}

void SwellGoal::start()
{
	creeper.getNavigation().stop();
	target = creeper.getAttackTarget();
}

void SwellGoal::stop()
{
	target = nullptr;
}

void SwellGoal::tick()
{
	if (target == nullptr)
		creeper.setSwellDir(-1);
	else if (creeper.distanceToSqr(*target) > 49.0)
		creeper.setSwellDir(-1);
	else if (!creeper.canSeeCached(*target))
		creeper.setSwellDir(-1);
	else
		creeper.setSwellDir(1);
}
