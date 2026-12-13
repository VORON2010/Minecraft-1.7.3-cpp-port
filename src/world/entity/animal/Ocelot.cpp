#include "world/entity/animal/Ocelot.h"
#include "world/level/tile/LeafTile.h"
#include "world/level/tile/GrassTile.h"

#include "nbt/CompoundTag.h"
#include "util/Mth.h"
#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/ai/CatGoals.h"
#include "world/entity/ai/CombatGoals.h"
#include "world/entity/ai/Controls.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/animal/Chicken.h"
#include "world/entity/player/Player.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/level/tile/Tile.h"
#include "world/phys/AABB.h"

namespace
{
	bool equalsIgnoreCase(const jstring &left, const jstring &right)
	{
		if (left.size() != right.size())
			return false;
		for (size_t i = 0; i < left.size(); ++i)
		{
			char16_t l = left[i];
			char16_t r = right[i];
			if (l >= u'A' && l <= u'Z') l += u'a' - u'A';
			if (r >= u'A' && r <= u'Z') r += u'a' - u'A';
			if (l != r)
				return false;
		}
		return true;
	}

	const float SNEAK_SPEED = 0.18f;
	const float WALK_SPEED = 0.23f;
	const float FOLLOW_SPEED = 0.3f;
	const float SPRINT_SPEED = 0.4f;
}

Ocelot::Ocelot(Level &level) : TamableAnimal(level)
{
	dataWatcher.addObject(18, static_cast<byte_t>(0));
	textureName = u"/mob/ozelot.png";
	setSize(0.6f, 0.8f);
	getNavigation().setCanFloat(true);
	auto tempt = std::make_unique<TemptGoal>(*this, SNEAK_SPEED, Items::fishRaw->getShiftedIndex(), true);
	temptGoal = tempt.get();
	goalSelector->addGoal(1, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(2, takeSitGoal());
	goalSelector->addGoal(3, std::move(tempt));
	goalSelector->addGoal(4, std::make_unique<AvoidEntityGoal>(*this, [](Entity &) { return false; }, true, 16.0f, WALK_SPEED, SPRINT_SPEED));
	goalSelector->addGoal(5, std::make_unique<FollowOwnerGoal>(*this, FOLLOW_SPEED, 10.0f, 5.0f));
	goalSelector->addGoal(6, std::make_unique<OcelotSitOnTileGoal>(*this, SPRINT_SPEED));
	goalSelector->addGoal(7, std::make_unique<LeapAtTargetGoal>(*this, 0.3f));
	goalSelector->addGoal(8, std::make_unique<OcelotAttackGoal>(*this));
	goalSelector->addGoal(9, std::make_unique<BreedGoal>(*this, WALK_SPEED));
	goalSelector->addGoal(10, std::make_unique<RandomStrollGoal>(*this, WALK_SPEED));
	goalSelector->addGoal(11, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 10.0f));
	targetSelector->addGoal(1, std::make_unique<NonTameRandomTargetGoal>(*this, [](Entity &e) { return dynamic_cast<Chicken *>(&e) != nullptr; }, 14.0f, 750, false));
}

void Ocelot::serverAiMobStep()
{
	MoveControl &control = getMoveControl();
	if (control.hasWantedPosition())
	{
		float speed = control.getSpeed();
		if (speed == SNEAK_SPEED)
		{
			setSneaking(true);
			isSprinting = false;
		}
		else if (speed == SPRINT_SPEED)
		{
			setSneaking(false);
			isSprinting = true;
		}
		else
		{
			setSneaking(false);
			isSprinting = false;
		}
	}
	else
	{
		setSneaking(false);
		isSprinting = false;
	}
}

bool Ocelot::canDespawn()
{
	return !isTame();
}

jstring Ocelot::getTexture()
{
	switch (getCatType())
	{
	case 0: return u"/mob/ozelot.png";
	case 1: return u"/mob/cat_black.png";
	case 2: return u"/mob/cat_red.png";
	case 3: return u"/mob/cat_siamese.png";
	default: return TamableAnimal::getTexture();
	}
}

void Ocelot::causeFallDamage(float distance)
{
	(void)distance;
}

void Ocelot::addAdditionalSaveData(CompoundTag &tag)
{
	TamableAnimal::addAdditionalSaveData(tag);
	tag.putInt(u"CatType", getCatType());
}

void Ocelot::readAdditionalSaveData(CompoundTag &tag)
{
	TamableAnimal::readAdditionalSaveData(tag);
	setCatType(tag.getInt(u"CatType"));
}

jstring Ocelot::getAmbientSound()
{
	if (!isTame())
		return u"";
	if (isInLove())
		return u"mob.cat.purr";
	return random.nextInt(4) == 0 ? u"mob.cat.purreow" : u"mob.cat.meow";
}

jstring Ocelot::getHurtSound() { return u"mob.cat.hitt"; }
jstring Ocelot::getDeathSound() { return u"mob.cat.hitt"; }
float Ocelot::getSoundVolume() { return 0.4f; }
int_t Ocelot::getDeathLoot() { return Items::leather->getShiftedIndex(); }

bool Ocelot::doHurtTarget(Entity &target)
{
	return target.hurt(this, 3);
}

bool Ocelot::hurt(Entity *source, int_t damage)
{
	sitGoal->wantToSit(false);
	return TamableAnimal::hurt(source, damage);
}

bool Ocelot::interact(Player &player)
{
	ItemInstance *held = player.inventory.getSelected();
	bool holding = held != nullptr && !held->isEmpty();
	if (isTame())
	{
		if (equalsIgnoreCase(player.name, getOwnerName()) && !level.isOnline && !(holding && isFood(*held)))
			sitGoal->wantToSit(!isSitting());
	}
	else if (temptGoal->isRunning() && holding && held->itemID == Items::fishRaw->getShiftedIndex() && player.distanceToSqr(*this) < 9.0)
	{
		if (!player.abilities.instabuild)
			held->stackSize--;
		if (held->stackSize <= 0)
			player.inventory.setItem(player.inventory.currentItem, ItemInstance());
		if (!level.isOnline)
		{
			if (random.nextInt(3) == 0)
			{
				setTame(true);
				setCatType(1 + level.random.nextInt(3));
				setOwnerName(player.name);
				spawnTamingParticles(true);
				sitGoal->wantToSit(true);
			}
			else
				spawnTamingParticles(false);
		}
		return true;
	}
	return TamableAnimal::interact(player);
}

std::shared_ptr<Animal> Ocelot::getBreedOffspring(Animal &partner)
{
	(void)partner;
	auto kitten = std::make_shared<Ocelot>(level);
	if (isTame())
	{
		kitten->setOwnerName(getOwnerName());
		kitten->setTame(true);
		kitten->setCatType(getCatType());
	}
	return kitten;
}

bool Ocelot::isFood(const ItemInstance &item) const
{
	return item.itemID == Items::fishRaw->getShiftedIndex();
}

bool Ocelot::canBreedWith(Animal &other)
{
	if (&other == this || !isTame())
		return false;
	auto *cat = dynamic_cast<Ocelot *>(&other);
	if (cat == nullptr || !cat->isTame())
		return false;
	return isInLove() && cat->isInLove();
}

int_t Ocelot::getCatType() const
{
	return dataWatcher.getWatchableObjectByte(18);
}

void Ocelot::setCatType(int_t type)
{
	dataWatcher.updateObject(18, static_cast<byte_t>(type));
}

bool Ocelot::canSpawn()
{
	if (level.random.nextInt(3) == 0)
		return false;
	if (!level.isUnobstructed(bb) || !level.getCubes(*this, bb).empty() || level.containsAnyLiquid(bb))
		return false;
	int_t tx = Mth::floor(x);
	int_t ty = Mth::floor(bb.y0);
	int_t tz = Mth::floor(z);
	if (ty < 63)
		return false;
	int_t below = level.getTile(tx, ty - 1, tz);
	return below == Tile::grass.id || below == Tile::leaves.id;
}

void Ocelot::setEntityVariety()
{
	if (level.random.nextInt(7) != 0)
		return;
	for (int_t i = 0; i < 2; ++i)
	{
		auto kitten = std::make_shared<Ocelot>(level);
		kitten->moveTo(x, y, z, yRot, 0.0f);
		kitten->setAge(-24000);
		level.addEntity(kitten);
	}
}
