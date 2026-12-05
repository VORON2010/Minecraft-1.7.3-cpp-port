#include "world/entity/animal/Pig.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/AnimalGoals.h"

#include "world/entity/monster/PigZombie.h"
#include "world/entity/player/Player.h"
#include "world/item/Items.h"
#include "world/item/Item.h"
#include "world/level/Level.h"
#include "world/stats/AchievementList.h"
#include "world/stats/Achievement.h"

Pig::Pig(Level &level) : Animal(level)
{
	dataWatcher.addObject(16, static_cast<byte_t>(0));
	textureName = u"/mob/pig.png";
	setSize(0.9f, 0.9f);
	getNavigation().setCanFloat(true);
	float speed = 0.25f;
	goalSelector->addGoal(0, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(1, std::make_unique<PanicGoal>(*this, 0.38f));
	auto control = std::make_unique<ControlledByPlayerGoal>(*this, 0.34f);
	controlGoal = control.get();
	goalSelector->addGoal(2, std::move(control));
	goalSelector->addGoal(3, std::make_unique<BreedGoal>(*this, speed));
	goalSelector->addGoal(4, std::make_unique<TemptGoal>(*this, 0.3f, Items::carrotOnAStick->getShiftedIndex(), false));
	goalSelector->addGoal(4, std::make_unique<TemptGoal>(*this, 0.3f, Items::carrot->getShiftedIndex(), false));
	goalSelector->addGoal(5, std::make_unique<FollowParentGoal>(*this, 0.28f));
	goalSelector->addGoal(6, std::make_unique<RandomStrollGoal>(*this, speed));
	goalSelector->addGoal(7, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 6.0f));
	goalSelector->addGoal(8, std::make_unique<RandomLookAroundGoal>(*this));
}

bool Pig::canBeControlledByRider()
{
	Player *player = dynamic_cast<Player *>(rider.get());
	if (player == nullptr)
		return false;
	ItemInstance *held = player->inventory.getSelected();
	return held != nullptr && !held->isEmpty() && held->itemID == Items::carrotOnAStick->getShiftedIndex();
}

bool Pig::interact(Player &player)
{
	if (Animal::interact(player))
		return true;
	if (!isSaddled() || level.isOnline || (rider != nullptr && rider.get() != &player))
		return false;
	auto self = level.getEntityRef(*this);
	if (self == nullptr)
		return false;
	player.ride(self);
	return true;
}

void Pig::onStruckByLightning(Entity &lightning)
{
	if (level.isOnline)
		return;
	auto pigZombie = std::make_shared<PigZombie>(level);
	pigZombie->moveTo(x, y, z, yRot, xRot);
	level.addEntity(pigZombie);
	remove();
}

void Pig::causeFallDamage(float distance)
{
	Animal::causeFallDamage(distance);
	if (distance > 5.0f && rider != nullptr)
	{
		if (Player *player = dynamic_cast<Player *>(rider.get()))
			player->triggerAchievement(*AchievementList::flyPig);
	}
}

void Pig::addAdditionalSaveData(CompoundTag &tag)
{
	Animal::addAdditionalSaveData(tag);
	tag.putBoolean(u"Saddle", isSaddled());
}

void Pig::readAdditionalSaveData(CompoundTag &tag)
{
	Animal::readAdditionalSaveData(tag);
	setSaddled(tag.getBoolean(u"Saddle"));
}

jstring Pig::getAmbientSound()
{
	return u"mob.pig.say";
}

jstring Pig::getHurtSound()
{
	return u"mob.pig.say";
}

jstring Pig::getDeathSound()
{
	return u"mob.pig.death";
}

void Pig::dropDeathLoot()
{
	int_t count = (random.nextInt(100) < 5) ? 2 : 1;
	if (lootBonus > 0)
		count += random.nextInt(1 + lootBonus);
	for (int_t i = 0; i < count; ++i)
		spawnAtLocation(ItemInstance(onFire > 0 ? Items::porkchopCooked->getShiftedIndex() : Items::porkchopRaw->getShiftedIndex(), 1, 0), 0.0f);
}

bool Pig::isSaddled() const
{
	return (dataWatcher.getWatchableObjectByte(16) & 1) != 0;
}

void Pig::setSaddled(bool saddled)
{
	dataWatcher.updateObject(16, static_cast<byte_t>(saddled ? 1 : 0));
}

std::shared_ptr<Animal> Pig::getBreedOffspring(Animal &partner)
{
	(void)partner;
	return std::make_shared<Pig>(level);
}

// 1.5.2 playStepSound
void Pig::playStepSound(int_t x, int_t y, int_t z, int_t tile)
{
	(void)x; (void)y; (void)z; (void)tile;
	level.playSoundAtEntity(*this, u"mob.pig.step", 0.15f, 1.0f);
}
