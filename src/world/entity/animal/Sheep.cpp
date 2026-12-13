#include "world/entity/animal/Sheep.h"
#include "world/entity/ai/PathNavigation.h"
#include "util/Mth.h"
#include "world/item/crafting/Recipes.h"
#include "world/item/crafting/CraftingContainer.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/AnimalGoals.h"

#include "world/entity/item/EntityItem.h"
#include "world/entity/player/Player.h"
#include "world/item/Items.h"
#include "world/level/tile/Tile.h"
#include "world/item/Item.h"
#include "world/level/Level.h"
#include "world/level/tile/ClothTile.h"

const float Sheep::COLORS[16][3] = {
	{1.0f, 1.0f, 1.0f}, {0.85f, 0.5f, 0.2f}, {0.7f, 0.3f, 0.85f}, {0.4f, 0.6f, 0.85f},
	{0.9f, 0.9f, 0.2f}, {0.5f, 0.8f, 0.1f}, {0.95f, 0.5f, 0.65f}, {0.3f, 0.3f, 0.3f},
	{0.6f, 0.6f, 0.6f}, {0.3f, 0.5f, 0.6f}, {0.5f, 0.25f, 0.7f}, {0.2f, 0.3f, 0.7f},
	{0.4f, 0.3f, 0.2f}, {0.4f, 0.5f, 0.2f}, {0.6f, 0.2f, 0.2f}, {0.1f, 0.1f, 0.1f}
};

Sheep::Sheep(Level &level) : Animal(level)
{
	dataWatcher.addObject(16, static_cast<byte_t>(0));
	textureName = u"/mob/sheep.png";
	setSize(0.9f, 1.3f);
	health = 8;
	float speed = 0.23f;
	getNavigation().setCanFloat(true);
	goalSelector->addGoal(0, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(1, std::make_unique<PanicGoal>(*this, 0.38f));
	goalSelector->addGoal(2, std::make_unique<BreedGoal>(*this, speed));
	goalSelector->addGoal(3, std::make_unique<TemptGoal>(*this, 0.25f, Items::wheat->getShiftedIndex(), false));
	goalSelector->addGoal(4, std::make_unique<FollowParentGoal>(*this, 0.25f));
	auto eat = std::make_unique<EatTileGoal>(*this);
	eatTileGoal = eat.get();
	goalSelector->addGoal(5, std::move(eat));
	goalSelector->addGoal(6, std::make_unique<RandomStrollGoal>(*this, speed));
	goalSelector->addGoal(7, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 6.0f));
	goalSelector->addGoal(8, std::make_unique<RandomLookAroundGoal>(*this));
}

void Sheep::serverAiStep()
{
	eatAnimationTick = eatTileGoal->getEatAnimationTick();
	Animal::serverAiStep();
}

void Sheep::handleEntityEvent(byte_t event)
{
	if (event == 10)
		eatAnimationTick = 40;
	else
		Animal::handleEntityEvent(event);
}

float Sheep::getHeadEatPositionScale(float a) const
{
	if (eatAnimationTick <= 0)
		return 0.0f;
	if (eatAnimationTick >= 4 && eatAnimationTick <= 36)
		return 1.0f;
	return eatAnimationTick < 4 ? (eatAnimationTick - a) / 4.0f : -((eatAnimationTick - 40) - a) / 4.0f;
}

float Sheep::getHeadEatAngleScale(float a) const
{
	if (eatAnimationTick > 4 && eatAnimationTick <= 36)
	{
		float progress = ((eatAnimationTick - 4) - a) / 32.0f;
		return Mth::PI / 5.0f + 0.21991149f * Mth::sin(progress * 28.7f);
	}
	return eatAnimationTick > 0 ? Mth::PI / 5.0f : xRot / (180.0f / Mth::PI);
}

void Sheep::ate()
{
	setSheared(false);
	if (isBaby())
	{
		int_t grown = getAge() + 1200;
		if (grown > 0)
			grown = 0;
		setAge(grown);
	}
}

bool Sheep::interact(Player &player)
{
	ItemInstance *selected = player.getSelectedItem();
	if (selected != nullptr && selected->itemID == Items::shears->getShiftedIndex() && !isSheared())
	{
		if (!level.isOnline)
		{
			setSheared(true);
			level.playSoundAtEntity(*this, u"mob.sheep.shear", 1.0f, 1.0f);
			int_t count = 2 + random.nextInt(3);
			for (int_t i = 0; i < count; ++i)
			{
				auto dropped = std::make_shared<EntityItem>(level, x, y + 1.0, z, ItemInstance(Tile::wool.id, 1, getFleeceColor()));
				dropped->yd += random.nextFloat() * 0.05f;
				dropped->xd += (random.nextFloat() - random.nextFloat()) * 0.1f;
				dropped->zd += (random.nextFloat() - random.nextFloat()) * 0.1f;
				level.addEntity(dropped);
			}
		}
		selected->damageItem(1, player);
		if (selected->isEmpty())
			player.removeSelectedItem();
		return true;
	}
	return Animal::interact(player);
}

void Sheep::dropDeathLoot()
{
	if (!isSheared())
		spawnAtLocation(ItemInstance(Tile::wool.id, 1, getFleeceColor()), 0.0f);
}

void Sheep::addAdditionalSaveData(CompoundTag &tag)
{
	Animal::addAdditionalSaveData(tag);
	tag.putBoolean(u"Sheared", isSheared());
	tag.putByte(u"Color", static_cast<byte_t>(getFleeceColor()));
}

void Sheep::readAdditionalSaveData(CompoundTag &tag)
{
	Animal::readAdditionalSaveData(tag);
	setSheared(tag.getBoolean(u"Sheared"));
	setFleeceColor(tag.getByte(u"Color"));
}

jstring Sheep::getAmbientSound()
{
	return u"mob.sheep.say";
}

jstring Sheep::getHurtSound()
{
	return u"mob.sheep.say";
}

jstring Sheep::getDeathSound()
{
	return u"mob.sheep.say";
}

int_t Sheep::getFleeceColor() const
{
	return dataWatcher.getWatchableObjectByte(16) & 15;
}

void Sheep::setFleeceColor(int_t color)
{
	byte_t value = dataWatcher.getWatchableObjectByte(16);
	dataWatcher.updateObject(16, static_cast<byte_t>((value & 240) | (color & 15)));
}

bool Sheep::isSheared() const
{
	return (dataWatcher.getWatchableObjectByte(16) & 16) != 0;
}

void Sheep::setSheared(bool sheared)
{
	byte_t value = dataWatcher.getWatchableObjectByte(16);
	if (sheared)
		dataWatcher.updateObject(16, static_cast<byte_t>(value | 16));
	else
		dataWatcher.updateObject(16, static_cast<byte_t>(value & -17));
}

int_t Sheep::getRandomFleeceColor(Random &random)
{
	int_t value = random.nextInt(100);
	if (value < 5) return 15;
	if (value < 10) return 7;
	if (value < 15) return 8;
	if (value < 18) return 12;
	return random.nextInt(500) == 0 ? 6 : 0;
}

std::shared_ptr<Animal> Sheep::getBreedOffspring(Animal &partner)
{
	// 1.5.2 SheepEntity.makeChild: the parents' dyes go through the crafting recipes
	auto child = std::make_shared<Sheep>(level);
	Sheep &other = static_cast<Sheep &>(partner);
	int_t dyeA = 15 - getFleeceColor();
	int_t dyeB = 15 - other.getFleeceColor();
	struct TwoDyes : CraftingContainer
	{
		ItemInstance slots[2];
		ItemInstance getItem(int_t x, int_t y) const override { return y == 0 && x >= 0 && x < 2 ? slots[x] : ItemInstance(); }
	} dyes;
	dyes.slots[0] = ItemInstance(Items::dyePowder->getShiftedIndex(), 1, dyeA);
	dyes.slots[1] = ItemInstance(Items::dyePowder->getShiftedIndex(), 1, dyeB);
	ItemInstance mixed = Recipes::getInstance().getItemFor(dyes);
	int_t dye = !mixed.isEmpty() && mixed.itemID == Items::dyePowder->getShiftedIndex() ? static_cast<int_t>(mixed.itemDamage) : (level.random.nextBoolean() ? dyeA : dyeB);
	child->setFleeceColor(15 - dye);
	return child;
}

// 1.5.2 playStepSound
void Sheep::playStepSound(int_t x, int_t y, int_t z, int_t tile)
{
	(void)x; (void)y; (void)z; (void)tile;
	level.playSoundAtEntity(*this, u"mob.sheep.step", 0.15f, 1.0f);
}

void Sheep::setEntityVariety()
{
	setFleeceColor(getRandomFleeceColor(level.random));
}
