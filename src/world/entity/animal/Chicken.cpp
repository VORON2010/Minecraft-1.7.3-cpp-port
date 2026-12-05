#include "world/entity/animal/Chicken.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/player/Player.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/AnimalGoals.h"

#include "world/item/Items.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/level/Level.h"

Chicken::Chicken(Level &level) : Animal(level)
{
	textureName = u"/mob/chicken.png";
	setSize(0.3f, 0.7f);
	health = 4;
	eggTime = random.nextInt(6000) + 6000;
	float speed = 0.25f;
	goalSelector->addGoal(0, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(1, std::make_unique<PanicGoal>(*this, 0.38f));
	goalSelector->addGoal(2, std::make_unique<BreedGoal>(*this, speed));
	goalSelector->addGoal(3, std::make_unique<TemptGoal>(*this, 0.25f, Items::seeds->getShiftedIndex(), false));
	goalSelector->addGoal(4, std::make_unique<FollowParentGoal>(*this, 0.28f));
	goalSelector->addGoal(5, std::make_unique<RandomStrollGoal>(*this, speed));
	goalSelector->addGoal(6, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 6.0f));
	goalSelector->addGoal(7, std::make_unique<RandomLookAroundGoal>(*this));
}

void Chicken::aiStep()
{
	Animal::aiStep();
	oFlapSpeed = flap;
	oFlap = flapSpeed;
	flapSpeed += (onGround ? -1.0f : 4.0f) * 0.3f;
	if (flapSpeed < 0.0f) flapSpeed = 0.0f;
	if (flapSpeed > 1.0f) flapSpeed = 1.0f;
	if (!onGround && flapping < 1.0f)
		flapping = 1.0f;
	flapping *= 0.9f;
	if (!onGround && yd < 0.0)
		yd *= 0.6;
	flap += flapping * 2.0f;
	if (!level.isOnline && --eggTime <= 0)
	{
		level.playSoundAtEntity(*this, u"mob.chicken.plop", 1.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		spawnAtLocation(ItemInstance(Items::egg->getShiftedIndex(), 1, 0), 0.0f);
		eggTime = random.nextInt(6000) + 6000;
	}
}

void Chicken::causeFallDamage(float distance)
{
	(void)distance;
}

jstring Chicken::getAmbientSound()
{
	return u"mob.chicken.say";
}

jstring Chicken::getHurtSound()
{
	return u"mob.chicken.hurt";
}

jstring Chicken::getDeathSound()
{
	return u"mob.chicken.hurt";
}

int_t Chicken::getDeathLoot()
{
	return Items::feather->getShiftedIndex();
}

void Chicken::dropDeathLoot()
{
	Animal::dropDeathLoot();
	spawnAtLocation(ItemInstance(onFire > 0 ? Items::chickenCooked->getShiftedIndex() : Items::chickenRaw->getShiftedIndex(), 1, 0), 0.0f);
}

std::shared_ptr<Animal> Chicken::getBreedOffspring(Animal &partner)
{
	(void)partner;
	return std::make_shared<Chicken>(level);
}

// 1.5.2 playStepSound
void Chicken::playStepSound(int_t x, int_t y, int_t z, int_t tile)
{
	(void)x; (void)y; (void)z; (void)tile;
	level.playSoundAtEntity(*this, u"mob.chicken.step", 0.15f, 1.0f);
}
