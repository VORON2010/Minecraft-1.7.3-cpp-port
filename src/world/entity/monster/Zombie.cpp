#include "world/entity/monster/Zombie.h"
#include "world/level/tile/PaneTile.h"
#include "world/level/tile/BedTile.h"

#include "nbt/CompoundTag.h"
#include "util/Mth.h"
#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/ai/CombatGoals.h"
#include "world/entity/ai/GolemGoals.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/npc/Villager.h"
#include "world/entity/player/Player.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/level/tile/Tile.h"

namespace
{
	const float WALK_SPEED = 0.23f;

	bool isPlayerEntity(Entity &entity) { return dynamic_cast<Player *>(&entity) != nullptr; }
	bool isVillagerEntity(Entity &entity) { return dynamic_cast<Villager *>(&entity) != nullptr; }
}

Zombie::Zombie(Level &level) : Monster(level)
{
	dataWatcher.addObject(12, static_cast<byte_t>(0));
	dataWatcher.addObject(13, static_cast<byte_t>(0));
	dataWatcher.addObject(14, static_cast<byte_t>(0));
	textureName = u"/mob/zombie.png";
	runSpeed = 0.5f;
	attackDamage = 5;
	health = getMaxHealth();
	getNavigation().setCanOpenDoors(true);
	getNavigation().setMaxDist(40.0f);
	goalSelector->addGoal(0, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(1, std::make_unique<BreakDoorGoal>(*this));
	goalSelector->addGoal(2, std::make_unique<MeleeAttackGoal>(*this, WALK_SPEED, false, isPlayerEntity));
	goalSelector->addGoal(3, std::make_unique<MeleeAttackGoal>(*this, WALK_SPEED, true, isVillagerEntity));
	goalSelector->addGoal(4, std::make_unique<MoveTowardsRestrictionGoal>(*this, WALK_SPEED));
	goalSelector->addGoal(5, std::make_unique<MoveThroughVillageGoal>(*this, WALK_SPEED, false));
	goalSelector->addGoal(6, std::make_unique<RandomStrollGoal>(*this, WALK_SPEED));
	goalSelector->addGoal(7, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 8.0f));
	goalSelector->addGoal(7, std::make_unique<RandomLookAroundGoal>(*this));
	targetSelector->addGoal(1, std::make_unique<HurtByTargetGoal>(*this, true));
	targetSelector->addGoal(2, std::make_unique<NearestAttackableTargetGoal>(*this, isPlayerEntity, true, 16.0f, 0, true));
	targetSelector->addGoal(2, std::make_unique<NearestAttackableTargetGoal>(*this, isVillagerEntity, false, 16.0f, 0, false));
}

jstring Zombie::getTexture()
{
	return isVillager() ? u"/mob/zombie_villager.png" : u"/mob/zombie.png";
}

float Zombie::getSpeedModifier()
{
	return Monster::getSpeedModifier() * (isBaby() ? 1.5f : 1.0f);
}

// 1.5.2 getArmorProtection: two points of natural armour, at most 20 in all
void Zombie::actuallyHurt(int_t dmg)
{
	if (!hurtBypassesArmor)
	{
		int_t armor = std::min<int_t>(getArmorValue() + 2, 20);
		int_t total = dmg * (25 - armor) + armorDamageSpill;
		dmg = total / 25;
		armorDamageSpill = total % 25;
	}
	health -= dmg;
}

bool Zombie::isBaby()
{
	return dataWatcher.getWatchableObjectByte(12) == 1;
}

void Zombie::setBaby(bool baby)
{
	// 1.5.2 writes 1 whatever it is given
	(void)baby;
	dataWatcher.updateObject(12, static_cast<byte_t>(1));
}

bool Zombie::isVillager() const
{
	return dataWatcher.getWatchableObjectByte(13) == 1;
}

void Zombie::setVillager(bool villager)
{
	dataWatcher.updateObject(13, static_cast<byte_t>(villager ? 1 : 0));
}

bool Zombie::isConverting() const
{
	return dataWatcher.getWatchableObjectByte(14) == 1;
}

void Zombie::aiStep()
{
	if (level.isDay() && !level.isOnline && !isBaby())
	{
		float brightness = getBrightness(1.0f);
		if (brightness > 0.5f && random.nextFloat() * 30.0f < (brightness - 0.4f) * 2.0f
			&& level.canSeeSky(Mth::floor(x), Mth::floor(y), Mth::floor(z)))
		{
			bool burn = true;
			if (ItemInstance *helmet = getEquipment(4))
			{
				if (helmet->getMaxDamage() > 0)
				{
					helmet->itemDamage += random.nextInt(2);
					if (helmet->itemDamage >= helmet->getMaxDamage())
						clearEquipment(4);
				}
				burn = false;
			}
			if (burn)
				setOnFire(8);
		}
	}
	Monster::aiStep();
}

void Zombie::tick()
{
	if (!level.isOnline && isConverting())
	{
		conversionTime -= getConversionProgress();
		if (conversionTime <= 0)
		{
			finishConversion();
			return;
		}
	}
	Monster::tick();
}

bool Zombie::doHurtTarget(Entity &target)
{
	bool hurt = Monster::doHurtTarget(target);
	if (hurt && getCarriedItem() == nullptr && onFire > 0 && random.nextFloat() < level.difficulty * 0.3f)
		target.setOnFire(2 * level.difficulty);
	return hurt;
}

int_t Zombie::getAttackDamage(Entity &target)
{
	ItemInstance *held = getCarriedItem();
	float missing = static_cast<float>(getMaxHealth() - health) / getMaxHealth();
	int_t damage = 3 + Mth::floor(missing * 4.0f);
	if (held != nullptr && held->getItem() != nullptr)
		damage += held->getItem()->getAttackDamage(*held, target);
	return damage;
}

jstring Zombie::getAmbientSound() { return u"mob.zombie.say"; }
jstring Zombie::getHurtSound() { return u"mob.zombie.hurt"; }
jstring Zombie::getDeathSound() { return u"mob.zombie.death"; }
int_t Zombie::getDeathLoot() { return Items::rottenFlesh->getShiftedIndex(); }

void Zombie::populateDefaultEquipmentSlots()
{
	Monster::populateDefaultEquipmentSlots();
	if (random.nextFloat() < (level.difficulty == 3 ? 0.05f : 0.01f))
	{
		if (random.nextInt(3) == 0)
			setEquipment(0, ItemInstance(Items::swordIron->getShiftedIndex(), 1, 0));
		else
			setEquipment(0, ItemInstance(Items::shovelIron->getShiftedIndex(), 1, 0));
	}
}

void Zombie::dropRareDeathLoot(int_t chance)
{
	(void)chance;
	switch (random.nextInt(3))
	{
	case 0: spawnAtLocation(ItemInstance(Items::ingotIron->getShiftedIndex(), 1, 0), 0.0f); break;
	case 1: spawnAtLocation(ItemInstance(Items::carrot->getShiftedIndex(), 1, 0), 0.0f); break;
	case 2: spawnAtLocation(ItemInstance(Items::potato->getShiftedIndex(), 1, 0), 0.0f); break;
	}
}

void Zombie::playStepSound(int_t x, int_t y, int_t z, int_t tile)
{
	(void)x;
	(void)y;
	(void)z;
	(void)tile;
	level.playSoundAtEntity(*this, u"mob.zombie.step", 0.15f, 1.0f);
}

void Zombie::addAdditionalSaveData(CompoundTag &tag)
{
	Monster::addAdditionalSaveData(tag);
	if (isBaby())
		tag.putBoolean(u"IsBaby", true);
	if (isVillager())
		tag.putBoolean(u"IsVillager", true);
	tag.putInt(u"ConversionTime", isConverting() ? conversionTime : -1);
}

void Zombie::readAdditionalSaveData(CompoundTag &tag)
{
	Monster::readAdditionalSaveData(tag);
	if (tag.getBoolean(u"IsBaby"))
		setBaby(true);
	if (tag.getBoolean(u"IsVillager"))
		setVillager(true);
	if (tag.contains(u"ConversionTime") && tag.getInt(u"ConversionTime") > -1)
		startConverting(tag.getInt(u"ConversionTime"));
}

void Zombie::killed(Mob &victim)
{
	Monster::killed(victim);
	if (level.difficulty < 2 || dynamic_cast<Villager *>(&victim) == nullptr)
		return;
	if (level.difficulty == 2 && random.nextBoolean())
		return;
	auto zombie = std::make_shared<Zombie>(level);
	zombie->moveTo(victim.x, victim.y, victim.z, victim.yRot, victim.xRot);
	victim.remove();
	zombie->setEntityVariety();
	zombie->setVillager(true);
	if (victim.isBaby())
		zombie->setBaby(true);
	level.addEntity(zombie);
	level.levelEvent(1016, static_cast<int_t>(x), static_cast<int_t>(y), static_cast<int_t>(z), 0);
}

void Zombie::setEntityVariety()
{
	static const float PICKUP_CHANCE[] = {0.0f, 0.1f, 0.15f, 0.45f};
	int_t difficulty = std::max<int_t>(0, std::min<int_t>(3, level.difficulty));
	setCanPickUpLoot(random.nextFloat() < PICKUP_CHANCE[difficulty]);
	if (level.random.nextFloat() < 0.05f)
		setVillager(true);
	populateDefaultEquipmentSlots();
	populateDefaultEquipmentEnchantments();
	// 1.5.2 puts a pumpkin on a quarter of the zombies on Halloween (31 October)
}

bool Zombie::interact(Player &player)
{
	ItemInstance *held = player.inventory.getSelected();
	if (held != nullptr && !held->isEmpty() && held->itemID == Items::appleGold->getShiftedIndex() && held->itemDamage == 0
		&& isVillager() && hasEffect(MobEffect::weakness))
	{
		if (!player.abilities.instabuild)
			held->stackSize--;
		if (held->stackSize <= 0)
			player.inventory.setItem(player.inventory.currentItem, ItemInstance());
		if (!level.isOnline)
			startConverting(random.nextInt(2401) + 3600);
		return true;
	}
	return false;
}

void Zombie::startConverting(int_t time)
{
	conversionTime = time;
	dataWatcher.updateObject(14, static_cast<byte_t>(1));
	removeEffect(MobEffect::weakness.id);
	addEffect(MobEffectInstance(MobEffect::damageBoost.id, time, std::min<int_t>(level.difficulty - 1, 0)));
	handleEntityEvent(16);
}

void Zombie::handleEntityEvent(byte_t event)
{
	if (event == 16)
		level.playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.zombie.remedy", 1.0f + random.nextFloat(), random.nextFloat() * 0.7f + 0.3f);
	else
		Monster::handleEntityEvent(event);
}

void Zombie::finishConversion()
{
	auto villager = std::make_shared<Villager>(level);
	villager->moveTo(x, y, z, yRot, xRot);
	villager->setEntityVariety();
	villager->setRewardPlayersInVillage();
	if (isBaby())
		villager->setAge(-24000);
	remove();
	level.addEntity(villager);
	villager->addEffect(MobEffectInstance(MobEffect::confusion.id, 200, 0));
	level.levelEvent(1017, static_cast<int_t>(x), static_cast<int_t>(y), static_cast<int_t>(z), 0);
}

int_t Zombie::getConversionProgress()
{
	int_t progress = 1;
	if (random.nextFloat() < 0.01f)
	{
		int_t found = 0;
		for (int_t xx = static_cast<int_t>(x) - 4; xx < static_cast<int_t>(x) + 4 && found < 14; ++xx)
			for (int_t yy = static_cast<int_t>(y) - 4; yy < static_cast<int_t>(y) + 4 && found < 14; ++yy)
				for (int_t zz = static_cast<int_t>(z) - 4; zz < static_cast<int_t>(z) + 4 && found < 14; ++zz)
				{
					int_t tile = level.getTile(xx, yy, zz);
					if (tile == Tile::ironBars.id || tile == Tile::bed.id)
					{
						if (random.nextFloat() < 0.3f)
							++progress;
						++found;
					}
				}
	}
	return progress;
}
