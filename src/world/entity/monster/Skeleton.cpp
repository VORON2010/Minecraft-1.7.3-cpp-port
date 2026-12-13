#include "world/entity/monster/Skeleton.h"

#include "nbt/CompoundTag.h"
#include "util/Mth.h"
#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/player/Player.h"
#include "world/entity/projectile/EntityArrow.h"
#include "world/item/Item.h"
#include "world/item/Items.h"
#include "world/item/enchantment/Enchantment.h"
#include "world/level/Level.h"
#include "world/stats/Achievement.h"
#include "world/stats/AchievementList.h"

namespace
{
	const float WALK_SPEED = 0.25f;

	bool isPlayerEntity(Entity &entity) { return dynamic_cast<Player *>(&entity) != nullptr; }
}

Skeleton::Skeleton(Level &level) : Monster(level)
{
	dataWatcher.addObject(13, static_cast<byte_t>(0));
	textureName = u"/mob/skeleton.png";
	health = getMaxHealth();
	auto ranged = std::make_unique<RangedAttackGoal>(*this, *this, WALK_SPEED, 20, 60, 15.0f);
	rangedGoal = ranged.get();
	rangedGoalOwned = std::move(ranged);
	auto melee = std::make_unique<MeleeAttackGoal>(*this, 0.31f, false, isPlayerEntity);
	meleeGoal = melee.get();
	meleeGoalOwned = std::move(melee);
	goalSelector->addGoal(1, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(2, std::make_unique<RestrictSunGoal>(*this));
	goalSelector->addGoal(3, std::make_unique<FleeSunGoal>(*this, WALK_SPEED));
	goalSelector->addGoal(5, std::make_unique<RandomStrollGoal>(*this, WALK_SPEED));
	goalSelector->addGoal(6, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 8.0f));
	goalSelector->addGoal(6, std::make_unique<RandomLookAroundGoal>(*this));
	targetSelector->addGoal(1, std::make_unique<HurtByTargetGoal>(*this, false));
	targetSelector->addGoal(2, std::make_unique<NearestAttackableTargetGoal>(*this, isPlayerEntity, true, 16.0f, 0, true));
	if (!level.isOnline)
		reassessWeaponGoal();
}

Skeleton::~Skeleton() = default;

void Skeleton::addAttackGoal(bool ranged)
{
	if (ranged && rangedGoalOwned != nullptr)
		goalSelector->addGoal(4, std::move(rangedGoalOwned));
	else if (!ranged && meleeGoalOwned != nullptr)
		goalSelector->addGoal(4, std::move(meleeGoalOwned));
}

void Skeleton::reassessWeaponGoal()
{
	if (rangedGoalOwned == nullptr)
		rangedGoalOwned = goalSelector->releaseGoal(rangedGoal);
	if (meleeGoalOwned == nullptr)
		meleeGoalOwned = goalSelector->releaseGoal(meleeGoal);
	ItemInstance *held = getCarriedItem();
	addAttackGoal(held != nullptr && held->itemID == Items::bow->getShiftedIndex());
}

jstring Skeleton::getTexture()
{
	return getSkeletonType() == 1 ? u"/mob/skeleton_wither.png" : Monster::getTexture();
}

jstring Skeleton::getAmbientSound() { return u"mob.skeleton.say"; }
jstring Skeleton::getHurtSound() { return u"mob.skeleton.hurt"; }
jstring Skeleton::getDeathSound() { return u"mob.skeleton.death"; }
int_t Skeleton::getDeathLoot() { return Items::arrow->getShiftedIndex(); }

void Skeleton::playStepSound(int_t x, int_t y, int_t z, int_t tile)
{
	(void)x;
	(void)y;
	(void)z;
	(void)tile;
	level.playSoundAtEntity(*this, u"mob.skeleton.step", 0.15f, 1.0f);
}

bool Skeleton::doHurtTarget(Entity &target)
{
	if (!Monster::doHurtTarget(target))
		return false;
	if (getSkeletonType() == 1)
		if (auto *mob = dynamic_cast<Mob *>(&target))
			mob->addEffect(MobEffectInstance(MobEffect::wither.id, 200, 0));
	return true;
}

int_t Skeleton::getAttackDamage(Entity &target)
{
	if (getSkeletonType() != 1)
		return Monster::getAttackDamage(target);
	ItemInstance *held = getCarriedItem();
	int_t damage = 4;
	if (held != nullptr && held->getItem() != nullptr)
		damage += held->getItem()->getAttackDamage(*held, target);
	return damage;
}

void Skeleton::aiStep()
{
	if (level.isDay() && !level.isOnline)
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

void Skeleton::die(Entity *source)
{
	Monster::die(source);
	// snipeSkeleton: an arrow from a player at least 50 blocks away
	Player *player = dynamic_cast<Player *>(source);
	if (player != nullptr && dynamic_cast<EntityArrow *>(Entity::damageProjectile) != nullptr)
	{
		double dx = player->x - x;
		double dz = player->z - z;
		if (dx * dx + dz * dz >= 2500.0)
			player->triggerAchievement(*AchievementList::snipeSkeleton);
	}
}

void Skeleton::dropDeathLoot()
{
	if (getSkeletonType() == 1)
	{
		int_t count = random.nextInt(3 + lootBonus) - 1;
		for (int_t i = 0; i < count; ++i)
			spawnAtLocation(ItemInstance(Items::coal->getShiftedIndex(), 1, 0), 0.0f);
	}
	else
	{
		int_t count = random.nextInt(3 + lootBonus);
		for (int_t i = 0; i < count; ++i)
			spawnAtLocation(ItemInstance(Items::arrow->getShiftedIndex(), 1, 0), 0.0f);
	}
	int_t bones = random.nextInt(3 + lootBonus);
	for (int_t i = 0; i < bones; ++i)
		spawnAtLocation(ItemInstance(Items::bone->getShiftedIndex(), 1, 0), 0.0f);
}

void Skeleton::dropRareDeathLoot(int_t chance)
{
	(void)chance;
	if (getSkeletonType() == 1)
		spawnAtLocation(ItemInstance(Items::skull->getShiftedIndex(), 1, 1), 0.0f);
}

void Skeleton::populateDefaultEquipmentSlots()
{
	Monster::populateDefaultEquipmentSlots();
	setEquipment(0, ItemInstance(Items::bow->getShiftedIndex(), 1, 0));
}

void Skeleton::setEntityVariety()
{
	static const float PICKUP_CHANCE[] = {0.0f, 0.1f, 0.15f, 0.45f};
	if (level.dimension != nullptr && level.dimension->id == -1 && random.nextInt(5) > 0)
	{
		setSkeletonType(1);
		setEquipment(0, ItemInstance(Items::swordStone->getShiftedIndex(), 1, 0));
	}
	else
	{
		populateDefaultEquipmentSlots();
		populateDefaultEquipmentEnchantments();
	}
	int_t difficulty = std::max<int_t>(0, std::min<int_t>(3, level.difficulty));
	setCanPickUpLoot(random.nextFloat() < PICKUP_CHANCE[difficulty]);
}

void Skeleton::setEquipment(int_t slot, const ItemInstance &item)
{
	Monster::setEquipment(slot, item);
	if (!level.isOnline && slot == 0)
		reassessWeaponGoal();
}

void Skeleton::performRangedAttack(Mob &target, float power)
{
	auto arrow = std::make_shared<EntityArrow>(level, *this, target, 1.6f, static_cast<float>(14 - level.difficulty * 4));
	ItemInstance *bow = getCarriedItem();
	int_t powerLevel = EnchantmentHelper::getEnchantmentLevel(Enchantment::arrowDamage.id, bow);
	int_t punch = EnchantmentHelper::getEnchantmentLevel(Enchantment::arrowKnockback.id, bow);
	arrow->damage = power * 2.0f + random.nextGaussian() * 0.25 + level.difficulty * 0.11f;
	if (powerLevel > 0)
		arrow->damage += powerLevel * 0.5 + 0.5;
	if (punch > 0)
		arrow->punchLevel = punch;
	if (EnchantmentHelper::getEnchantmentLevel(Enchantment::arrowFire.id, bow) > 0 || getSkeletonType() == 1)
		arrow->setOnFire(100);
	level.playSoundAtEntity(*this, u"random.bow", 1.0f, 1.0f / (random.nextFloat() * 0.4f + 0.8f));
	level.addEntity(arrow);
}

int_t Skeleton::getSkeletonType() const
{
	return dataWatcher.getWatchableObjectByte(13);
}

void Skeleton::setSkeletonType(int_t type)
{
	dataWatcher.updateObject(13, static_cast<byte_t>(type));
	fireImmune = type == 1;
	if (type == 1)
		setSize(0.72f, 2.34f);
	else
		setSize(0.6f, 1.8f);
}

void Skeleton::addAdditionalSaveData(CompoundTag &tag)
{
	Monster::addAdditionalSaveData(tag);
	tag.putByte(u"SkeletonType", static_cast<byte_t>(getSkeletonType()));
}

void Skeleton::readAdditionalSaveData(CompoundTag &tag)
{
	Monster::readAdditionalSaveData(tag);
	if (tag.contains(u"SkeletonType"))
		setSkeletonType(tag.getByte(u"SkeletonType"));
	reassessWeaponGoal();
}
