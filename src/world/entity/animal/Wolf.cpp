#include "world/entity/animal/Wolf.h"

#include "nbt/CompoundTag.h"
#include "util/Mth.h"
#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/ai/CombatGoals.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/animal/Sheep.h"
#include "world/entity/player/Player.h"
#include "world/entity/projectile/EntityArrow.h"
#include "world/item/Item.h"
#include "world/item/ItemFood.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"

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

	const float WALK_SPEED = 0.3f;
}

Wolf::Wolf(Level &level) : TamableAnimal(level)
{
	dataWatcher.addObject(18, health);
	dataWatcher.addObject(19, static_cast<byte_t>(0));
	// ClothTile.getTileDataForItemAuxValue(1): a red collar
	dataWatcher.addObject(20, static_cast<byte_t>(14));
	textureName = u"/mob/wolf.png";
	setSize(0.6f, 0.8f);
	health = 8;
	getNavigation().setCanFloat(true);
	goalSelector->addGoal(1, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(2, takeSitGoal());
	goalSelector->addGoal(3, std::make_unique<LeapAtTargetGoal>(*this, 0.4f));
	goalSelector->addGoal(4, std::make_unique<MeleeAttackGoal>(*this, WALK_SPEED, true));
	goalSelector->addGoal(5, std::make_unique<FollowOwnerGoal>(*this, WALK_SPEED, 10.0f, 2.0f));
	goalSelector->addGoal(6, std::make_unique<BreedGoal>(*this, WALK_SPEED));
	goalSelector->addGoal(7, std::make_unique<RandomStrollGoal>(*this, WALK_SPEED));
	goalSelector->addGoal(8, std::make_unique<BegGoal>(*this, 8.0f));
	goalSelector->addGoal(9, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 8.0f));
	goalSelector->addGoal(9, std::make_unique<RandomLookAroundGoal>(*this));
	targetSelector->addGoal(1, std::make_unique<OwnerHurtByTargetGoal>(*this));
	targetSelector->addGoal(2, std::make_unique<OwnerHurtTargetGoal>(*this));
	targetSelector->addGoal(3, std::make_unique<HurtByTargetGoal>(*this, true));
	targetSelector->addGoal(4, std::make_unique<NonTameRandomTargetGoal>(*this, [](Entity &e) { return dynamic_cast<Sheep *>(&e) != nullptr; }, 16.0f, 200, false));
}

void Wolf::setAttackTarget(const std::shared_ptr<Mob> &target)
{
	TamableAnimal::setAttackTarget(target);
	if (dynamic_cast<Player *>(target.get()) != nullptr)
		setAngry(true);
}

void Wolf::serverAiMobStep()
{
	dataWatcher.updateObject(18, health);
}

jstring Wolf::getTexture()
{
	if (isTame())
		return u"/mob/wolf_tame.png";
	return isAngry() ? u"/mob/wolf_angry.png" : TamableAnimal::getTexture();
}

void Wolf::addAdditionalSaveData(CompoundTag &tag)
{
	TamableAnimal::addAdditionalSaveData(tag);
	tag.putBoolean(u"Angry", isAngry());
	tag.putByte(u"CollarColor", static_cast<byte_t>(getCollarColor()));
}

void Wolf::readAdditionalSaveData(CompoundTag &tag)
{
	TamableAnimal::readAdditionalSaveData(tag);
	setAngry(tag.getBoolean(u"Angry"));
	if (tag.contains(u"CollarColor"))
		setCollarColor(tag.getByte(u"CollarColor"));
}

bool Wolf::canDespawn()
{
	return isAngry() && !isTame();
}

jstring Wolf::getAmbientSound()
{
	if (isAngry())
		return u"mob.wolf.growl";
	if (random.nextInt(3) == 0)
		return isTame() && dataWatcher.getWatchableObjectInt(18) < 10 ? u"mob.wolf.whine" : u"mob.wolf.panting";
	return u"mob.wolf.bark";
}

jstring Wolf::getHurtSound() { return u"mob.wolf.hurt"; }
jstring Wolf::getDeathSound() { return u"mob.wolf.death"; }
float Wolf::getSoundVolume() { return 0.4f; }
int_t Wolf::getDeathLoot() { return -1; }

void Wolf::playStepSound(int_t x, int_t y, int_t z, int_t tile)
{
	(void)x;
	(void)y;
	(void)z;
	(void)tile;
	level.playSoundAtEntity(*this, u"mob.wolf.step", 0.15f, 1.0f);
}

void Wolf::aiStep()
{
	TamableAnimal::aiStep();
	if (!level.isOnline && wet && !isShaking && !hasPath() && onGround)
	{
		isShaking = true;
		shakeAnim = 0.0f;
		shakeAnimO = 0.0f;
	}
}

void Wolf::tick()
{
	TamableAnimal::tick();
	interestedAngleO = interestedAngle;
	if (isInterested())
		interestedAngle += (1.0f - interestedAngle) * 0.4f;
	else
		interestedAngle += (0.0f - interestedAngle) * 0.4f;
	if (isInterested())
		keepCurrentTarget(10);
	if (Entity::isWet())
	{
		wet = true;
		isShaking = false;
		shakeAnim = 0.0f;
		shakeAnimO = 0.0f;
	}
	else if ((wet || isShaking) && isShaking)
	{
		if (shakeAnim == 0.0f)
			level.playSoundAtEntity(*this, u"mob.wolf.shake", getSoundVolume(), (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		shakeAnimO = shakeAnim;
		shakeAnim += 0.05f;
		if (shakeAnimO >= 2.0f)
		{
			wet = false;
			isShaking = false;
			shakeAnimO = 0.0f;
			shakeAnim = 0.0f;
		}
		if (shakeAnim > 0.4f)
		{
			float bottom = static_cast<float>(bb.y0);
			int_t count = static_cast<int_t>(Mth::sin((shakeAnim - 0.4f) * Mth::PI) * 7.0f);
			for (int_t i = 0; i < count; ++i)
			{
				float ox = (random.nextFloat() * 2.0f - 1.0f) * bbWidth * 0.5f;
				float oz = (random.nextFloat() * 2.0f - 1.0f) * bbWidth * 0.5f;
				level.addParticle(u"splash", x + ox, bottom + 0.8f, z + oz, xd, yd, zd);
			}
		}
	}
}

float Wolf::getWetShade(float a) const
{
	return 0.75f + (shakeAnimO + (shakeAnim - shakeAnimO) * a) / 2.0f * 0.25f;
}

float Wolf::getBodyRollAngle(float a, float offset) const
{
	float progress = (shakeAnimO + (shakeAnim - shakeAnimO) * a + offset) / 1.8f;
	if (progress < 0.0f)
		progress = 0.0f;
	else if (progress > 1.0f)
		progress = 1.0f;
	return Mth::sin(progress * Mth::PI) * Mth::sin(progress * Mth::PI * 11.0f) * 0.15f * Mth::PI;
}

float Wolf::getHeadRollAngle(float a) const
{
	return (interestedAngleO + (interestedAngle - interestedAngleO) * a) * 0.15f * Mth::PI;
}

float Wolf::getHeadHeight()
{
	return bbHeight * 0.8f;
}

int_t Wolf::getMaxHeadXRot()
{
	return isSitting() ? 20 : TamableAnimal::getMaxHeadXRot();
}

bool Wolf::hurt(Entity *source, int_t damage)
{
	sitGoal->wantToSit(false);
	if (source != nullptr && dynamic_cast<Player *>(source) == nullptr && dynamic_cast<EntityArrow *>(source) == nullptr)
		damage = (damage + 1) / 2;
	return TamableAnimal::hurt(source, damage);
}

bool Wolf::doHurtTarget(Entity &target)
{
	return target.hurt(this, isTame() ? 4 : 2);
}

bool Wolf::interact(Player &player)
{
	ItemInstance *held = player.inventory.getSelected();
	bool holding = held != nullptr && !held->isEmpty();
	if (isTame())
	{
		if (holding)
		{
			if (auto *food = dynamic_cast<ItemFood *>(held->getItem()))
			{
				if (food->isWolfsFavoriteMeat() && dataWatcher.getWatchableObjectInt(18) < 20)
				{
					if (!player.abilities.instabuild)
						held->stackSize--;
					heal(food->getHealAmount());
					if (held->stackSize <= 0)
						player.inventory.setItem(player.inventory.currentItem, ItemInstance());
					return true;
				}
			}
			else if (held->itemID == Items::dyePowder->getShiftedIndex())
			{
				int_t color = ~held->itemDamage & 15;
				if (color != getCollarColor())
				{
					setCollarColor(color);
					if (!player.abilities.instabuild && --held->stackSize <= 0)
						player.inventory.setItem(player.inventory.currentItem, ItemInstance());
					return true;
				}
			}
		}
		held = player.inventory.getSelected();
		holding = held != nullptr && !held->isEmpty();
		if (equalsIgnoreCase(player.name, getOwnerName()) && !level.isOnline && !(holding && isFood(*held)))
		{
			sitGoal->wantToSit(!isSitting());
			jumping = false;
			setPath(nullptr);
		}
	}
	else if (holding && held->itemID == Items::bone->getShiftedIndex() && !isAngry())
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
				setPath(nullptr);
				setAttackTarget(nullptr);
				sitGoal->wantToSit(true);
				health = 20;
				setOwnerName(player.name);
				spawnTamingParticles(true);
			}
			else
				spawnTamingParticles(false);
		}
		return true;
	}
	return TamableAnimal::interact(player);
}

void Wolf::handleEntityEvent(byte_t event)
{
	if (event == 8)
	{
		isShaking = true;
		shakeAnim = 0.0f;
		shakeAnimO = 0.0f;
	}
	else
		TamableAnimal::handleEntityEvent(event);
}

float Wolf::getTailAngle()
{
	if (isAngry())
		return 1.5393804f;
	return isTame() ? (0.55f - (20 - dataWatcher.getWatchableObjectInt(18)) * 0.02f) * Mth::PI : Mth::PI / 5.0f;
}

bool Wolf::isFood(const ItemInstance &item) const
{
	auto *food = dynamic_cast<ItemFood *>(item.getItem());
	return food != nullptr && food->isWolfsFavoriteMeat();
}

bool Wolf::isAngry() const
{
	return (dataWatcher.getWatchableObjectByte(16) & 2) != 0;
}

void Wolf::setAngry(bool angry)
{
	byte_t flags = dataWatcher.getWatchableObjectByte(16);
	dataWatcher.updateObject(16, static_cast<byte_t>(angry ? flags | 2 : flags & ~2));
}

int_t Wolf::getCollarColor() const
{
	return dataWatcher.getWatchableObjectByte(20) & 15;
}

void Wolf::setCollarColor(int_t color)
{
	dataWatcher.updateObject(20, static_cast<byte_t>(color & 15));
}

std::shared_ptr<Animal> Wolf::getBreedOffspring(Animal &partner)
{
	(void)partner;
	auto pup = std::make_shared<Wolf>(level);
	const jstring &owner = getOwnerName();
	bool blank = true;
	for (char16_t c : owner)
		if (c > u' ')
			blank = false;
	if (!blank)
	{
		pup->setOwnerName(owner);
		pup->setTame(true);
	}
	return pup;
}

void Wolf::setIsInterested(bool interested)
{
	dataWatcher.updateObject(19, static_cast<byte_t>(interested ? 1 : 0));
}

bool Wolf::isInterested() const
{
	return dataWatcher.getWatchableObjectByte(19) == 1;
}

bool Wolf::canBreedWith(Animal &other)
{
	if (&other == this || !isTame())
		return false;
	auto *wolf = dynamic_cast<Wolf *>(&other);
	if (wolf == nullptr || !wolf->isTame() || wolf->isSitting())
		return false;
	return isInLove() && wolf->isInLove();
}
