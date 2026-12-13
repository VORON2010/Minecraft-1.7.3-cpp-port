#include "world/entity/animal/TamableAnimal.h"

#include "nbt/CompoundTag.h"
#include "world/entity/ai/CombatGoals.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"

TamableAnimal::TamableAnimal(Level &level) : Animal(level)
{
	dataWatcher.addObject(16, static_cast<byte_t>(0));
	dataWatcher.addObject(17, jstring());
	ownedSitGoal = std::make_unique<SitGoal>(*this);
	sitGoal = ownedSitGoal.get();
}

TamableAnimal::~TamableAnimal() = default;

std::unique_ptr<Goal> TamableAnimal::takeSitGoal()
{
	return std::move(ownedSitGoal);
}

void TamableAnimal::addAdditionalSaveData(CompoundTag &tag)
{
	Animal::addAdditionalSaveData(tag);
	tag.putString(u"Owner", getOwnerName());
	tag.putBoolean(u"Sitting", isSitting());
}

void TamableAnimal::readAdditionalSaveData(CompoundTag &tag)
{
	Animal::readAdditionalSaveData(tag);
	jstring owner = tag.getString(u"Owner");
	if (!owner.empty())
	{
		setOwnerName(owner);
		setTame(true);
	}
	sitGoal->wantToSit(tag.getBoolean(u"Sitting"));
	setSitting(tag.getBoolean(u"Sitting"));
}

void TamableAnimal::spawnTamingParticles(bool success)
{
	jstring particle = success ? u"heart" : u"smoke";
	for (int_t i = 0; i < 7; ++i)
	{
		double xa = random.nextGaussian() * 0.02;
		double ya = random.nextGaussian() * 0.02;
		double za = random.nextGaussian() * 0.02;
		level.addParticle(particle, x + random.nextFloat() * bbWidth * 2.0f - bbWidth, y + 0.5 + random.nextFloat() * bbHeight,
			z + random.nextFloat() * bbWidth * 2.0f - bbWidth, xa, ya, za);
	}
}

void TamableAnimal::handleEntityEvent(byte_t event)
{
	if (event == 7)
		spawnTamingParticles(true);
	else if (event == 6)
		spawnTamingParticles(false);
	else
		Animal::handleEntityEvent(event);
}

bool TamableAnimal::isTame() const
{
	return (dataWatcher.getWatchableObjectByte(16) & 4) != 0;
}

void TamableAnimal::setTame(bool tame)
{
	byte_t flags = dataWatcher.getWatchableObjectByte(16);
	dataWatcher.updateObject(16, static_cast<byte_t>(tame ? flags | 4 : flags & ~4));
}

bool TamableAnimal::isSitting() const
{
	return (dataWatcher.getWatchableObjectByte(16) & 1) != 0;
}

void TamableAnimal::setSitting(bool sitting)
{
	byte_t flags = dataWatcher.getWatchableObjectByte(16);
	dataWatcher.updateObject(16, static_cast<byte_t>(sitting ? flags | 1 : flags & ~1));
}

const jstring &TamableAnimal::getOwnerName() const
{
	return dataWatcher.getWatchableObjectString(17);
}

void TamableAnimal::setOwnerName(const jstring &name)
{
	dataWatcher.updateObject(17, name);
}

// World.getPlayer(name)
std::shared_ptr<Mob> TamableAnimal::getOwner()
{
	const jstring &owner = getOwnerName();
	for (const auto &player : level.players)
		if (player->name == owner)
			return player;
	return nullptr;
}
