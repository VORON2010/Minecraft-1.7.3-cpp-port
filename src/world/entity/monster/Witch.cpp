#include "world/entity/monster/Witch.h"

#include <cmath>

#include "util/Mth.h"
#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/effect/MobEffect.h"
#include "world/entity/player/Player.h"
#include "world/entity/projectile/ThrownPotion.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/item/PotionItem.h"
#include "world/level/Level.h"

namespace
{
	bool isPlayerEntity(Entity &entity) { return dynamic_cast<Player *>(&entity) != nullptr; }

	const float WALK_SPEED = 0.25f;
}

Witch::Witch(Level &level) : Monster(level)
{
	dataWatcher.addObject(21, static_cast<byte_t>(0));
	textureName = u"/mob/villager/witch.png";
	health = getMaxHealth();
	goalSelector->addGoal(1, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(2, std::make_unique<RangedAttackGoal>(*this, *this, WALK_SPEED, 60, 60, 10.0f));
	goalSelector->addGoal(2, std::make_unique<RandomStrollGoal>(*this, WALK_SPEED));
	goalSelector->addGoal(3, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 8.0f));
	goalSelector->addGoal(3, std::make_unique<RandomLookAroundGoal>(*this));
	targetSelector->addGoal(1, std::make_unique<HurtByTargetGoal>(*this, false));
	targetSelector->addGoal(2, std::make_unique<NearestAttackableTargetGoal>(*this, isPlayerEntity, true, 16.0f, 0, true));
}

jstring Witch::getAmbientSound() { return u"mob.witch.idle"; }
jstring Witch::getHurtSound() { return u"mob.witch.hurt"; }
jstring Witch::getDeathSound() { return u"mob.witch.death"; }

bool Witch::isDrinkingPotion() const
{
	return dataWatcher.getWatchableObjectByte(21) == 1;
}

void Witch::setUsingItem(bool drinking)
{
	dataWatcher.updateObject(21, static_cast<byte_t>(drinking ? 1 : 0));
}

void Witch::aiStep()
{
	if (!level.isOnline)
	{
		if (isDrinkingPotion())
		{
			if (usingTime-- <= 0)
			{
				setUsingItem(false);
				ItemInstance held;
				bool hadItem = false;
				if (ItemInstance *item = getCarriedItem())
				{
					held = *item;
					hadItem = true;
				}
				clearEquipment(0);
				if (hadItem && held.itemID == Items::potion->getShiftedIndex())
				{
					auto *potion = static_cast<PotionItem *>(Items::potion);
					for (const MobEffectInstance &effect : potion->getMobEffects(held.itemDamage))
						addEffect(MobEffectInstance(effect));
				}
			}
		}
		else
		{
			int_t potion = -1;
			std::shared_ptr<Mob> target = getAttackTarget();
			if (random.nextFloat() < 0.15f && onFire > 0 && !hasEffect(MobEffect::fireResistance))
				potion = 16307;
			else if (random.nextFloat() < 0.05f && health < getMaxHealth())
				potion = 16341;
			else if (random.nextFloat() < 0.25f && target != nullptr && !hasEffect(MobEffect::movementSpeed) && target->distanceToSqr(*this) > 121.0)
				potion = 16274;
			else if (random.nextFloat() < 0.25f && target != nullptr && !hasEffect(MobEffect::movementSpeed) && target->distanceToSqr(*this) > 121.0)
				potion = 16274;
			if (potion > -1)
			{
				ItemInstance bottle(Items::potion->getShiftedIndex(), 1, potion);
				setEquipment(0, bottle);
				usingTime = Items::potion->getUseDuration(bottle);
				setUsingItem(true);
			}
		}
		if (random.nextFloat() < 7.5E-4f)
			spawnMagicParticles();
	}
	Monster::aiStep();
}

// 1.5.2 handleEntityEvent(15)
void Witch::spawnMagicParticles()
{
	int_t count = random.nextInt(35) + 10;
	for (int_t i = 0; i < count; ++i)
		level.addParticle(u"witchMagic", x + random.nextGaussian() * 0.13f, bb.y1 + 0.5 + random.nextGaussian() * 0.13f,
			z + random.nextGaussian() * 0.13f, 0.0, 0.0, 0.0);
}

bool Witch::hurt(Entity *source, int_t dmg)
{
	currentHurtSource = source;
	bool result = Monster::hurt(source, dmg);
	currentHurtSource = nullptr;
	return result;
}

// 1.5.2 applyArmorToDamage: her own splashes do nothing, magic only 15 percent
void Witch::actuallyHurt(int_t dmg)
{
	if (currentHurtSource == this)
		dmg = 0;
	if (hurtIsMagic)
		dmg = static_cast<int_t>(dmg * 0.15);
	Monster::actuallyHurt(dmg);
}

float Witch::getSpeedModifier()
{
	float speed = Monster::getSpeedModifier();
	if (isDrinkingPotion())
		speed *= 0.75f;
	return speed;
}

void Witch::dropDeathLoot()
{
	Item *const loot[] = {Items::glowstoneDust, Items::sugar, Items::redstone, Items::spiderEye, Items::glassBottle, Items::gunpowder, Items::stick, Items::stick};
	int_t kinds = random.nextInt(3) + 1;
	for (int_t i = 0; i < kinds; ++i)
	{
		int_t count = random.nextInt(3);
		Item *item = loot[random.nextInt(8)];
		if (lootBonus > 0)
			count += random.nextInt(lootBonus + 1);
		for (int_t j = 0; j < count; ++j)
			spawnAtLocation(ItemInstance(item->getShiftedIndex(), 1, 0), 0.0f);
	}
}

void Witch::performRangedAttack(Mob &target, float power)
{
	(void)power;
	if (isDrinkingPotion())
		return;
	auto potion = std::make_shared<ThrownPotion>(level, *this, 32732);
	potion->xRot -= -20.0f;
	double dx = target.x + target.xd - x;
	double dy = target.y + target.getHeadHeight() - 1.1f - y;
	double dz = target.z + target.zd - z;
	float dist = Mth::sqrt(dx * dx + dz * dz);
	if (dist >= 8.0f && !target.hasEffect(MobEffect::movementSlowdown))
		potion->setPotionValue(32698);
	else if (target.health >= 8 && !target.hasEffect(MobEffect::poison))
		potion->setPotionValue(32660);
	else if (dist <= 3.0f && !target.hasEffect(MobEffect::weakness) && random.nextFloat() < 0.25f)
		potion->setPotionValue(32696);
	potion->shoot(dx, dy + dist * 0.2f, dz, 0.75f, 8.0f);
	level.addEntity(potion);
}
