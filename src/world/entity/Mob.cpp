#include "world/entity/Mob.h"
#include "world/level/tile/PumpkinTile.h"
#include "world/level/tile/Tile.h"
#include "world/item/Items.h"
#include "world/item/ItemSword.h"
#include "world/item/ItemArmor.h"
#include "world/entity/item/EntityItem.h"
#include "nbt/FloatTag.h"
#include "world/entity/projectile/EntityArrow.h"
#include "world/entity/player/Player.h"
#include "world/item/enchantment/Enchantment.h"

#include "world/level/Level.h"
#include "world/level/tile/LadderTile.h"
#include "world/level/material/Material.h"
#include "world/level/material/LiquidMaterial.h"
#include "world/item/ItemInstance.h"

#include "util/Mth.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "world/entity/item/ExperienceOrb.h"
#include "world/entity/ai/Goal.h"
#include "world/entity/ai/Controls.h"
#include "world/entity/ai/PathNavigation.h"
#include <algorithm>

Mob::Mob(Level &level) : Entity(level)
{
	blocksBuilding = true;
	footSize = 0.5f;
	goalSelector = std::make_unique<GoalSelector>();
	targetSelector = std::make_unique<GoalSelector>();
	lookControl = std::make_unique<LookControl>(*this);
	moveControl = std::make_unique<MoveControl>(*this);
	jumpControl = std::make_unique<JumpControl>(*this);
	bodyControl = std::make_unique<BodyControl>(*this);
	navigation = std::make_unique<PathNavigation>(*this, level, 16.0f);
}

Mob::~Mob()
{
}

// 1.5.2 VisibilityCache: one line-of-sight check per entity per tick
bool Mob::canSeeCached(Entity &entity)
{
	if (std::find(sensingSeen.begin(), sensingSeen.end(), &entity) != sensingSeen.end())
		return true;
	if (std::find(sensingUnseen.begin(), sensingUnseen.end(), &entity) != sensingUnseen.end())
		return false;
	bool seen = canSee(entity);
	(seen ? sensingSeen : sensingUnseen).push_back(&entity);
	return seen;
}

// 1.5.2 getSafeFallDistance: a mob chasing someone risks a longer drop while it is healthy
int_t Mob::getMaxFallDistance()
{
	if (getAttackTarget() == nullptr)
		return 3;
	int_t risk = static_cast<int_t>(static_cast<float>(health) - static_cast<float>(getMaxHealth()) * 0.33f);
	risk -= (3 - level.difficulty) * 4;
	if (risk < 0)
		risk = 0;
	return risk + 3;
}

// 1.5.2 serverTickAi (newAi)
void Mob::serverAiStep()
{
	noActionTime++;
	checkDespawn();
	sensingSeen.clear();
	sensingUnseen.clear();
	targetSelector->tick();
	goalSelector->tick();
	navigation->tick();
	serverAiMobStep();
	moveControl->tick();
	lookControl->tick();
	jumpControl->tick();
}

void Mob::defineSynchedData()
{

}

bool Mob::canSee(Entity &entity)
{
	Vec3 *from = Vec3::newTemp(x, y + getHeadHeight(), z);
	Vec3 *to = Vec3::newTemp(entity.x, entity.y + entity.getHeadHeight(), entity.z);
	return level.clip(*from, *to).type == HitResult::Type::NONE;
}

jstring Mob::getTexture()
{
	return textureName;
}

bool Mob::isPickable()
{
	return !removed;
}

bool Mob::isPushable()
{
	return !removed;
}

float Mob::getHeadHeight()
{
	return bbHeight * 0.85f;
}

int_t Mob::getAmbientSoundInterval()
{
	return 80;
}

void Mob::baseTick()
{
	oAttackAnim = attackAnim;

	Entity::baseTick();

	// 1.5.2 baseTick: a dead victim is forgotten
	if (std::shared_ptr<Mob> victim = lastHurtMob.lock())
		if (!victim->isAlive())
			lastHurtMob.reset();

	// 1.5.2 baseTick: the attacker is forgotten after 100 ticks or when it dies
	if (std::shared_ptr<Mob> attacker = lastHurtByMob.lock())
	{
		if (!attacker->isAlive())
			setLastHurtByMob(nullptr);
		else if (lastHurtByMobTime > 0)
			--lastHurtByMobTime;
		else
			setLastHurtByMob(nullptr);
	}

	if (random.nextInt(1000) < ambientSoundTime++)
	{
		const jstring &ambientSound = getAmbientSound();
		ambientSoundTime = -getAmbientSoundInterval();
		if (!ambientSound.empty())
		{
			level.playSoundAtEntity(*this, ambientSound, getSoundVolume(),
				getVoicePitch());
		}
	}

	if (isAlive() && isInWall())
		hurt(nullptr, 1);

	if (fireImmune || level.isOnline)
		onFire = 0;

	if (isAlive() && isUnderLiquid(static_cast<const Material &>(Material::water)) && !isWaterMob() && !hasEffect(MobEffect::waterBreathing))
	{
		airSupply = decreaseAirSupply(airSupply);
		if (airSupply == -20)
		{
			airSupply = 0;
			for (int_t i = 0; i < 8; ++i)
			{
				float xo = random.nextFloat() - random.nextFloat();
				float yo = random.nextFloat() - random.nextFloat();
				float zo = random.nextFloat() - random.nextFloat();
				level.addParticle(u"bubble", x + xo, y + yo, z + zo, xd, yd, zd);
			}
			hurt(nullptr, 2);
		}

		onFire = 0;
	}
	else
	{
		airSupply = airCapacity;
	}

	oTilt = tilt;
	if (attackTime > 0) attackTime--;
	if (hurtTime > 0) hurtTime--;
	if (invulnerableTime > 0) invulnerableTime--;
	if (lastHurtByPlayerTime > 0) lastHurtByPlayerTime--;

	if (health <= 0)
	{
		tickDeath();
	}

	tickEffects();

	animStepO = animStep;
	yBodyRotO = yBodyRot;
	yHeadRotO = yHeadRot;
	yRotO = yRot;
	xRotO = xRot;
}

// 1.0 MobEntity.tickPostDeath; the ender dragon replaces it
void Mob::tickDeath()
{
	{
		deathTime++;
		if (deathTime == 20 && !level.isOnline && (lastHurtByPlayerTime > 0 || alwaysDropsExperience()))
		{
			int_t xp = getExperienceReward();
			while (xp > 0)
			{
				int_t orbValue = ExperienceOrb::getExperienceValue(xp);
				xp -= orbValue;
				level.addEntity(std::make_shared<ExperienceOrb>(level, x, y, z, orbValue));
			}
		}
		if (deathTime > 20)
		{
			beforeRemove();
			remove();
			for (int_t i = 0; i < 20; ++i)
			{
				double xa = random.nextGaussian() * 0.02;
				double ya = random.nextGaussian() * 0.02;
				double za = random.nextGaussian() * 0.02;
				level.addParticle(
					u"explode",
					x + random.nextFloat() * bbWidth * 2.0f - bbWidth,
					y + random.nextFloat() * bbHeight,
					z + random.nextFloat() * bbWidth * 2.0f - bbWidth,
					xa, ya, za);
			}
		}
	}

}

void Mob::playAmbientSound()
{
	const jstring &ambientSound = getAmbientSound();
	if (!ambientSound.empty())
	{
		level.playSoundAtEntity(*this, ambientSound, getSoundVolume(),
			getVoicePitch());
	}
}

void Mob::spawnAnim()
{
	for (int_t i = 0; i < 20; ++i)
	{
		double xa = random.nextGaussian() * 0.02;
		double ya = random.nextGaussian() * 0.02;
		double za = random.nextGaussian() * 0.02;
		double scale = 10.0;
		level.addParticle(
			u"explode",
			x + random.nextFloat() * bbWidth * 2.0f - bbWidth - xa * scale,
			y + random.nextFloat() * bbHeight - ya * scale,
			z + random.nextFloat() * bbWidth * 2.0f - bbWidth - za * scale,
			xa, ya, za);
	}
}

void Mob::rideTick()
{
	Entity::rideTick();
	oRun = run;
	run = 0.0f;
}

void Mob::lerpTo(double x, double y, double z, float yRot, float xRot, int_t steps)
{
	heightOffset = 0.0f;
	lx = x;
	ly = y;
	lz = z;
	lyr = yRot;
	lxr = xRot;
	lSteps = steps;
}

void Mob::superTick()
{
	Entity::tick();
}

void Mob::tick()
{
	Entity::tick();

	aiStep();

	double fxd = x - xo;
	double fzd = z - zo;
	float fd = Mth::sqrt(fxd * fxd + fzd * fzd);

	float targetBodyRot = yBodyRot;
	float speedAnimStep = 0.0f;

	oRun = run;

	float targetRun = 0.0f;
	if (fd > 0.05f)
	{
		targetRun = 1.0f;
		speedAnimStep = fd * 3.0f;
		targetBodyRot = static_cast<float>(std::atan2(fzd, fxd)) * 180.0f / Mth::PI - 90.0f;
	}

	if (attackAnim > 0.0f)
		targetBodyRot = yRot;

	if (!onGround)
		targetRun = 0.0f;

	run += (targetRun - run) * 0.3f;

	if (useNewAi())
		bodyControl->clientTick();
	else
	{
		float deltaBodyRot = targetBodyRot - yBodyRot;
		while (deltaBodyRot < -180.0f) deltaBodyRot += 360.0f;
		while (deltaBodyRot >= 180.0f) deltaBodyRot -= 360.0f;

		yBodyRot += deltaBodyRot * 0.3f;

		float deltaYRot = yRot - yBodyRot;
		while (deltaYRot < -180.0f) deltaYRot += 360.0f;
		while (deltaYRot >= 180.0f) deltaYRot -= 360.0f;

		bool rotAtLimit = deltaYRot < -90.0f || deltaYRot >= 90.0f;
		if (deltaYRot < -75.0f) deltaYRot = -75.0f;
		if (deltaYRot >= 75.0f) deltaYRot = 75.0f;

		yBodyRot = yRot - deltaYRot;
		if (deltaYRot * deltaYRot > 2500.0f)
			yBodyRot += deltaYRot * 0.2f;

		if (rotAtLimit)
			speedAnimStep *= -1.0f;
	}

	while (yRot - yRotO < -180.0f) yRotO -= 360.0f;
	while (yRot - yRotO >= 180.0f) yRotO += 360.0f;

	while (yBodyRot - yBodyRotO < -180.0f) yBodyRotO -= 360.0f;
	while (yBodyRot - yBodyRotO >= 180.0f) yBodyRotO += 360.0f;

	while (xRot - xRotO < -180.0f) xRotO -= 360.0f;
	while (xRot - xRotO >= 180.0f) xRotO += 360.0f;

	while (yHeadRot - yHeadRotO < -180.0f) yHeadRotO -= 360.0f;
	while (yHeadRot - yHeadRotO >= 180.0f) yHeadRotO += 360.0f;

	animStep += speedAnimStep;
}

void Mob::setSize(float width, float height)
{
	Entity::setSize(width, height);
}

void Mob::heal(int_t heal)
{
	if (health > 0)
	{
		health += heal;
		if (health > 20)
			health = 20;
		invulnerableTime = invulnerableDuration / 2;
	}
}

bool Mob::hurt(Entity *source, int_t dmg)
{
	if (level.isOnline)
		return false;
	noActionTime = 0;
	if (health <= 0)
		return false;

	dmg = applyEffectDamageReduction(dmg);
	walkAnimSpeed = 1.5f;
	bool playEffects = true;

	if (static_cast<float>(invulnerableTime) > static_cast<float>(invulnerableDuration) / 2.0f)
	{
		if (dmg <= lastHurt)
			return false;
		actuallyHurt(dmg - lastHurt);
		lastHurt = dmg;
		playEffects = false;
	}
	else
	{
		lastHurt = dmg;
		lastHealth = health;
		invulnerableTime = invulnerableDuration;
		actuallyHurt(dmg);
		hurtTime = hurtDuration = 10;
	}

	hurtDir = 0.0f;
	// 1.5.2 damage(): remember who hit us, panic and revenge goals read it
	if (source != nullptr)
	{
		// DamageSource.getAttacker: an arrow counts as its shooter
		std::shared_ptr<Entity> cause = level.getEntityRef(*source);
		if (auto *arrow = dynamic_cast<EntityArrow *>(source))
			cause = arrow->owner.lock();
		if (auto attacker = std::dynamic_pointer_cast<Mob>(cause))
			setLastHurtByMob(attacker);
	}
	if (source != nullptr && source->isPlayer())
		lastHurtByPlayerTime = 60;
	if (playEffects)
	{
		markHurt();
		if (source != nullptr)
		{
			double dx = source->x - x;
			double dz = source->z - z;
			while (dx * dx + dz * dz < 1.0E-4)
			{
				dx = (random.nextFloat() - random.nextFloat()) * 0.01;
				dz = (random.nextFloat() - random.nextFloat()) * 0.01;
			}
			hurtDir = static_cast<float>(std::atan2(dz, dx) * 180.0 / Mth::PI) - yRot;
			knockback(*source, dmg, dx, dz);
		}
		else
		{
			hurtDir = static_cast<float>(static_cast<int_t>(random.nextFloat() * 2.0f) * 180);
		}
	}

	if (health <= 0)
	{
		if (playEffects)
		{
			jstring deathSound = getDeathSound();
			if (!deathSound.empty())
				level.playSoundAtEntity(*this, deathSound, getSoundVolume(), getVoicePitch());
		}
		die(source);
	}
	else if (playEffects)
	{
		jstring hurtSound = getHurtSound();
		if (!hurtSound.empty())
			level.playSoundAtEntity(*this, hurtSound, getSoundVolume(), getVoicePitch());
	}

	return true;
}

void Mob::animateHurt()
{
	hurtTime = hurtDuration = 10;
	hurtDir = 0.0f;
}

void Mob::actuallyHurt(int_t dmg)
{
	// 1.5.2 damageAfterArmorResistance for mobs wearing armour
	if (!hurtBypassesArmor && !isPlayer())
	{
		int_t total = dmg * (25 - getArmorValue()) + armorDamageSpill;
		dmg = total / 25;
		armorDamageSpill = total % 25;
	}
	health -= dmg;
}

float Mob::getSoundVolume()
{
	return 1.0f;
}

// 1.5.2 getSoundPitch: babies squeak half an octave up
float Mob::getVoicePitch()
{
	return isBaby() ? (random.nextFloat() - random.nextFloat()) * 0.2f + 1.5f : (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f;
}

jstring Mob::getAmbientSound()
{
	return u"";
}

jstring Mob::getHurtSound()
{
	return u"damage.hit";
}

jstring Mob::getDeathSound()
{
	return u"damage.hit";
}

void Mob::knockback(Entity &source, int_t unknown, double x, double z)
{
	float dist = Mth::sqrt(x * x + z * z);
	if (dist <= 0.0f)
		return;
	float strength = 0.4f;

	xd /= 2.0;
	yd /= 2.0;
	zd /= 2.0;

	xd -= x / dist * strength;
	yd += 0.4f;
	zd -= z / dist * strength;

	if (yd > 0.4f)
		yd = 0.4f;
}

void Mob::die(Entity *source)
{
	if (deathScore >= 0 && source != nullptr)
		source->awardKillScore(*this, deathScore);
	// 1.5.2 onKill: the killer (or the shooter of the arrow) hears about it
	Entity *killer = source;
	std::shared_ptr<Entity> shooter;
	if (auto *arrow = dynamic_cast<EntityArrow *>(source))
	{
		shooter = arrow->owner.lock();
		killer = shooter.get();
	}
	if (auto *killerMob = dynamic_cast<Mob *>(killer))
		killerMob->killed(*this);
	dead = true;
	if (!level.isOnline)
	{
		// 1.0: looting on the killer's weapon
		lootBonus = 0;
		if (Player *player = dynamic_cast<Player *>(source))
			lootBonus = EnchantmentHelper::getKillingLootBonus(player->inventory);
		if (!isBaby())
		{
			dropDeathLoot();
			dropEquipment(lastHurtByPlayerTime > 0, lootBonus);
			if (lastHurtByPlayerTime > 0)
			{
				int_t roll = random.nextInt(200) - lootBonus;
				if (roll < 5)
					dropRareDeathLoot(roll <= 0 ? 1 : 0);
			}
		}
		lootBonus = 0;
	}
}

void Mob::dropDeathLoot()
{
	int_t loot = getDeathLoot();
	if (loot <= 0)
		return;

	int_t count = random.nextInt(3);
	if (lootBonus > 0)
		count += random.nextInt(lootBonus + 1);
	for (int_t i = 0; i < count; ++i)
		spawnAtLocation(ItemInstance(loot, 1, 0), 0.0f);
}

int_t Mob::getDeathLoot()
{
	return 0;
}

void Mob::causeFallDamage(float distance)
{
	Entity::causeFallDamage(distance);
	int_t fallDamage = Mth::ceil(distance - 3.0f);
	if (fallDamage <= 0)
		return;

	// 1.5.2: the landing thud depends on how hard the fall was
	level.playSoundAtEntity(*this, fallDamage > 4 ? u"damage.fallbig" : u"damage.fallsmall", 1.0f, 1.0f);

	Entity::damageKind = static_cast<int_t>(DamageKind::FALL);
	hurt(nullptr, fallDamage);
	Entity::damageKind = 0;

	int_t tileX = Mth::floor(x);
	int_t tileY = Mth::floor(y - 0.2 - heightOffset);
	int_t tileZ = Mth::floor(z);
	int_t tile = level.getTile(tileX, tileY, tileZ);
	if (tile <= 0)
		return;

	Tile *landedTile = Tile::tiles[tile];
	if (landedTile == nullptr || landedTile->soundType == nullptr)
		return;

	StepSound *ss = landedTile->soundType;
	level.playSoundAtEntity(*this, ss->getStepSound(), ss->getVolume() * 0.5f, ss->getPitch() * 0.75f);
}

void Mob::travel(float x, float z)
{
	if (isInWater())
	{
		double oy = y;

		moveRelative(x, z, 0.02f);
		move(xd, yd, zd);

		xd *= 0.8;
		yd *= 0.8;
		zd *= 0.8;
		yd -= 0.02;

		if (horizontalCollision && isFree(xd, yd + 0.6 - y + oy, zd))
			yd = 0.3;
	}
	else if (isInLava())
	{
		double oy = y;

		moveRelative(x, z, 0.02f);
		move(xd, yd, zd);

		xd *= 0.5;
		yd *= 0.5;
		zd *= 0.5;
		yd -= 0.02;

		if (horizontalCollision && isFree(xd, yd + 0.6 - y + oy, zd))
			yd = 0.3;
	}
	else
	{
		float friction = 0.91f;
		if (onGround)
		{
			friction = 0.546f;
			int_t tile = level.getTile(Mth::floor(this->x), Mth::floor(bb.y0) - 1, Mth::floor(this->z));
			if (tile > 0)
				friction = Tile::tiles[tile]->friction * 0.91f;
		}

		float acceleration = 0.16277136f / (friction * friction * friction);
		// 1.5.2: goal AI walks at the speed MoveControl set (it already has the modifier)
		float groundSpeed = useNewAi() ? speed : landSpeed * getSpeedModifier();
		moveRelative(x, z, onGround ? (groundSpeed * acceleration) : flyingSpeed);

		friction = 0.91f;
		if (onGround)
		{
			friction = 0.546f;
			int_t tile = level.getTile(Mth::floor(this->x), Mth::floor(bb.y0) - 1, Mth::floor(this->z));
			if (tile > 0)
				friction = Tile::tiles[tile]->friction * 0.91f;
		}

		if (onLadder())
		{
			float clamp = 0.15f;
			if (xd < -clamp) xd = -clamp;
			if (xd > clamp) xd = clamp;
			if (zd < -clamp) zd = -clamp;
			if (zd > clamp) zd = clamp;
			fallDistance = 0.0f;
			if (yd < -0.15) yd = -0.15;
			if (isSneaking() && yd < 0.0) yd = 0.0;
		}

		move(xd, yd, zd);

		if (horizontalCollision && onLadder())
			yd = 0.2;

		yd -= 0.08;
		yd *= 0.98;
		xd *= friction;
		zd *= friction;
	}

	walkAnimSpeedO = walkAnimSpeed;
	double fdx = this->x - this->xo;
	double fdz = this->z - this->zo;
	float targetWalkAnimSpeed = Mth::sqrt(fdx * fdx + fdz * fdz) * 4.0f;
	if (targetWalkAnimSpeed > 1.0f) targetWalkAnimSpeed = 1.0f;
	walkAnimSpeed += (targetWalkAnimSpeed - walkAnimSpeed) * 0.4f;
	walkAnimPos += walkAnimSpeed;
}

bool Mob::onLadder()
{
	int_t tx = Mth::floor(x);
	int_t ty = Mth::floor(bb.y0);
	int_t tz = Mth::floor(z);
	return level.getTile(tx, ty, tz) == Tile::ladder.id;
}

bool Mob::isShootable()
{
	return true;
}

void Mob::addAdditionalSaveData(CompoundTag &tag)
{
	tag.putShort(u"Health", static_cast<short_t>(health));
	tag.putShort(u"HurtTime", static_cast<short_t>(hurtTime));
	tag.putShort(u"DeathTime", static_cast<short_t>(deathTime));
	tag.putShort(u"AttackTime", static_cast<short_t>(attackTime));
	tag.putBoolean(u"CanPickUpLoot", pickUpLoot);
	tag.putBoolean(u"PersistenceRequired", persistenceRequired);
	auto equipmentList = std::make_shared<ListTag>();
	for (const ItemInstance &stack : equipment)
	{
		auto stackTag = std::make_shared<CompoundTag>();
		if (!stack.isEmpty())
			stack.save(*stackTag);
		equipmentList->add(stackTag);
	}
	tag.put(u"Equipment", equipmentList);
	auto chances = std::make_shared<ListTag>();
	for (float chance : equipmentDropChance)
		chances->add(std::make_shared<FloatTag>(chance));
	tag.put(u"DropChances", chances);
	if (!activeEffects.empty())
	{
		auto list = std::make_shared<ListTag>();
		for (const auto &entry : activeEffects)
		{
			auto effectTag = std::make_shared<CompoundTag>();
			effectTag->putByte(u"Id", static_cast<byte_t>(entry.second.getId()));
			effectTag->putByte(u"Amplifier", static_cast<byte_t>(entry.second.getAmplifier()));
			effectTag->putInt(u"Duration", entry.second.getDuration());
			effectTag->putBoolean(u"Ambient", entry.second.isAmbient());
			list->add(effectTag);
		}
		tag.put(u"ActiveEffects", list);
	}
}

void Mob::readAdditionalSaveData(CompoundTag &tag)
{
	health = tag.getShort(u"Health");
	if (!tag.contains(u"Health"))
		health = 10;
	hurtTime = tag.getShort(u"HurtTime");
	deathTime = tag.getShort(u"DeathTime");
	attackTime = tag.getShort(u"AttackTime");
	pickUpLoot = tag.getBoolean(u"CanPickUpLoot");
	persistenceRequired = tag.getBoolean(u"PersistenceRequired");
	if (tag.contains(u"Equipment"))
	{
		std::shared_ptr<ListTag> list = tag.getList(u"Equipment");
		for (int_t i = 0; i < 5 && i < list->size(); ++i)
		{
			auto stackTag = std::dynamic_pointer_cast<CompoundTag>(list->get(i));
			equipment[i] = ItemInstance();
			if (stackTag != nullptr && stackTag->contains(u"id"))
				equipment[i].load(*stackTag);
		}
	}
	if (tag.contains(u"DropChances"))
	{
		std::shared_ptr<ListTag> list = tag.getList(u"DropChances");
		for (int_t i = 0; i < 5 && i < list->size(); ++i)
			if (auto chance = std::dynamic_pointer_cast<FloatTag>(list->get(i)))
				equipmentDropChance[i] = chance->data;
	}
	if (tag.contains(u"ActiveEffects"))
	{
		std::shared_ptr<ListTag> list = tag.getList(u"ActiveEffects");
		for (int_t i = 0; i < list->size(); ++i)
		{
			auto effectTag = std::dynamic_pointer_cast<CompoundTag>(list->get(i));
			if (effectTag == nullptr)
				continue;
			int_t id = effectTag->getByte(u"Id");
			if (id <= 0 || id >= 32 || MobEffect::effects[id] == nullptr)
				continue;
			activeEffects[id] = MobEffectInstance(id, effectTag->getInt(u"Duration"), effectTag->getByte(u"Amplifier"), effectTag->getBoolean(u"Ambient"));
		}
		effectsDirty = true;
	}
}

bool Mob::isAlive()
{
	return !removed && health > 0;
}

bool Mob::isWaterMob()
{
	return false;
}

void Mob::aiStep()
{
	if (noJumpDelay > 0)
		--noJumpDelay;
	if (lSteps > 0)
	{
		double xd = x + (lx - x) / lSteps;
		double yd = y + (ly - y) / lSteps;
		double zd = z + (lz - z) / lSteps;

		double deltaYRot = lyr - yRot;
		while (deltaYRot < -180.0f) deltaYRot += 360.0f;
		while (deltaYRot >= 180.0f) deltaYRot -= 360.0f;

		yRot = static_cast<float>(yRot + deltaYRot / lSteps);
		xRot = static_cast<float>(xRot + (lxr - xRot) / lSteps);

		--lSteps;

		setPos(xd, yd, zd);
		setRot(yRot, xRot);
	}

	if (health <= 0)
	{
		jumping = false;
		xxa = 0.0f;
		yya = 0.0f;
		yRotA = 0.0f;
	}
	else if (!interpolateOnly)
	{
		if (useNewAi())
			serverAiStep();
		else
			updateAi();
	}
	if (!useNewAi())
		yHeadRot = yRot;


	bool inWater = isInWater();
	bool inLava = isInLava();

	if (jumping)
	{
		if (inWater)
			yd += 0.04;
		else if (inLava)
			yd += 0.04;
		else if (onGround && noJumpDelay == 0)
		{
			jumpFromGround();
			noJumpDelay = 10;
		}
	}
	else
		noJumpDelay = 0;


	xxa *= 0.98f;
	yya *= 0.98f;
	yRotA *= 0.9f;
	travel(xxa, yya);

	const auto &entities = level.getEntities(this, *bb.grow(0.2, 0.0f, 0.2));
	if (!entities.empty())
	{
		for (const auto &entity : entities)
		{
			if (entity->isPushable())
				doPush(*entity);
		}
	}
	if (!level.isOnline && pickUpLoot && !dead)
		pickUpNearbyLoot();
}

void Mob::doPush(Entity &entity)
{
	entity.push(*this);
}

void Mob::jumpFromGround()
{
	yd = 0.42;
	if (const MobEffectInstance *jumpBoost = getEffect(MobEffect::jump))
		yd += static_cast<double>((jumpBoost->getAmplifier() + 1) * 0.1f);
}

void Mob::checkDespawn()
{
	if (persistenceRequired)
	{
		noActionTime = 0;
		return;
	}
	std::shared_ptr<Player> nearestPlayer = level.getNearestPlayer(*this, -1.0);
	if (canDespawn() && nearestPlayer != nullptr)
	{
		double dx = nearestPlayer->x - x;
		double dy = nearestPlayer->y - y;
		double dz = nearestPlayer->z - z;
		double distanceSqr = dx * dx + dy * dy + dz * dz;
		if (distanceSqr > 16384.0)
			remove();

		if (noActionTime > 600 && random.nextInt(800) == 0)
		{
			if (distanceSqr < 1024.0)
				noActionTime = 0;
			else
				remove();
		}
	}

}

void Mob::updateAi()
{
	noActionTime++;
	checkDespawn();
	std::shared_ptr<Player> nearestPlayer;
	xxa = 0.0f;
	yya = 0.0f;
	float lookRange = 8.0f;
	if (random.nextFloat() < 0.02f)
	{
		nearestPlayer = level.getNearestPlayer(*this, lookRange);
		if (nearestPlayer != nullptr)
		{
			lookingAt = nearestPlayer;
			lookTime = 10 + random.nextInt(20);
		}
		else
		{
			yRotA = (random.nextFloat() - 0.5f) * 20.0f;
		}
	}

	if (lookingAt != nullptr)
	{
		lookAt(*lookingAt, 10.0f, static_cast<float>(getMaxHeadXRot()));
		if (lookTime-- <= 0 || lookingAt->removed || lookingAt->distanceToSqr(*this) > lookRange * lookRange)
			lookingAt = nullptr;
	}
	else
	{
		if (random.nextFloat() < 0.05f)
			yRotA = (random.nextFloat() - 0.5f) * 20.0f;

		yRot += yRotA;
		xRot = defaultLookAngle;
	}

	bool inWater = isInWater();
	bool inLava = isInLava();
	if (inWater || inLava)
		jumping = random.nextFloat() < 0.8f;
}

bool Mob::canDespawn()
{
	return true;
}

void Mob::lookAt(Entity &entity, float yawSpeed, float pitchSpeed)
{
	double dx = entity.x - x;
	double dz = entity.z - z;
	double dy;
	if (Mob *mob = dynamic_cast<Mob *>(&entity))
		dy = y + getHeadHeight() - (mob->y + mob->getHeadHeight());
	else
		dy = (entity.bb.y0 + entity.bb.y1) / 2.0 - (y + getHeadHeight());

	double flatDistance = Mth::sqrt(dx * dx + dz * dz);
	float targetYRot = static_cast<float>(std::atan2(dz, dx) * 180.0 / Mth::PI) - 90.0f;
	float targetXRot = static_cast<float>(-(std::atan2(dy, flatDistance) * 180.0 / Mth::PI));
	xRot = -rotlerp(xRot, targetXRot, pitchSpeed);
	yRot = rotlerp(yRot, targetYRot, yawSpeed);
}

int_t Mob::getMaxHeadXRot()
{
	return 40;
}

float Mob::rotlerp(float from, float to, float speed)
{
	float delta = to - from;
	while (delta < -180.0f) delta += 360.0f;
	while (delta >= 180.0f) delta -= 360.0f;

	if (delta > speed) delta = speed;
	if (delta < -speed) delta = -speed;
	return from + delta;
}

void Mob::beforeRemove()
{

}

bool Mob::canSpawn()
{
	return level.isUnobstructed(bb) && level.getCubes(*this, bb).empty() && !level.containsAnyLiquid(bb);
}

void Mob::outOfWorld()
{
	Entity::damageKind = static_cast<int_t>(DamageKind::OUT_OF_WORLD);
	hurt(nullptr, 4);
	Entity::damageKind = 0;
}

float Mob::getAttackAnim(float a)
{
	float f = attackAnim - oAttackAnim;
	if (f < 0.0f) f++;
	return oAttackAnim + f * a;
}

Vec3 *Mob::getPos(float a)
{
	if (a == 1.0f)
		return Vec3::newTemp(x, y, z);

	double xd = xo + (x - xo) * a;
	double yd = yo + (y - yo) * a;
	double zd = zo + (z - zo) * a;
	return Vec3::newTemp(xd, yd, zd);
}

Vec3 *Mob::getLookAngle()
{
	return getViewVector(1.0f);
}

Vec3 *Mob::getViewVector(float a)
{
	if (a == 1.0f)
	{
		float cy = Mth::cos(-yRot * Mth::DEGRAD - Mth::PI);
		float sy = Mth::sin(-yRot * Mth::DEGRAD - Mth::PI);
		float cx = -Mth::cos(-xRot * Mth::DEGRAD);
		float sx = Mth::sin(-xRot * Mth::DEGRAD);
		return Vec3::newTemp(sy * cx, sx, cy * cx);
	}
	else
	{
		float xa = yRotO + (yRot - yRotO) * a;
		float ya = xRotO + (xRot - xRotO) * a;
		float cy = Mth::cos(-xa * Mth::DEGRAD - Mth::PI);
		float sy = Mth::sin(-xa * Mth::DEGRAD - Mth::PI);
		float cx = -Mth::cos(-ya * Mth::DEGRAD);
		float sx = Mth::sin(-ya * Mth::DEGRAD);
		return Vec3::newTemp(sy * cx, sx, cy * cx);
	}
}

HitResult Mob::pick(double length, float a)
{
	Vec3 *pos = getPos(a);
	Vec3 *look = getViewVector(a);
	Vec3 *to = pos->add(look->x * length, look->y * length, look->z * length);
	return level.clip(*pos, *to);
}

int_t Mob::getMaxSpawnClusterSize()
{
	return 4;
}

ItemInstance *Mob::getCarriedItem()
{
	return getEquipment(0);
}

ItemInstance *Mob::getEquipment(int_t slot)
{
	return equipment[slot].isEmpty() ? nullptr : &equipment[slot];
}

void Mob::setEquipment(int_t slot, const ItemInstance &item)
{
	equipment[slot] = item;
}

int_t Mob::getArmorValue()
{
	int_t total = 0;
	for (const ItemInstance &stack : equipment)
		if (!stack.isEmpty())
			if (auto *armor = dynamic_cast<ItemArmor *>(stack.getItem()))
				total += armor->damageReduceAmount;
	return total;
}

int_t Mob::getEquipmentSlotForItem(const ItemInstance &item)
{
	if (item.itemID == Tile::pumpkin.id || (Items::skull != nullptr && item.itemID == Items::skull->getShiftedIndex()))
		return 4;
	if (auto *armor = dynamic_cast<ItemArmor *>(item.getItem()))
	{
		switch (armor->armorType)
		{
		case 0: return 4;
		case 1: return 3;
		case 2: return 2;
		case 3: return 1;
		}
	}
	return 0;
}

Item *Mob::getArmorItemForSlot(int_t slot, int_t tier)
{
	// leather, gold, chain, iron, diamond
	static ItemArmor **const pieces[4][5] = {
		{&Items::bootsLeather, &Items::bootsGold, &Items::bootsChain, &Items::bootsIron, &Items::bootsDiamond},
		{&Items::legsLeather, &Items::legsGold, &Items::legsChain, &Items::legsIron, &Items::legsDiamond},
		{&Items::plateLeather, &Items::plateGold, &Items::plateChain, &Items::plateIron, &Items::plateDiamond},
		{&Items::helmetLeather, &Items::helmetGold, &Items::helmetChain, &Items::helmetIron, &Items::helmetDiamond},
	};
	if (slot < 1 || slot > 4 || tier < 0 || tier > 4)
		return nullptr;
	return *pieces[slot - 1][tier];
}

void Mob::dropEquipment(bool hitByPlayer, int_t looting)
{
	for (int_t slot = 0; slot < 5; ++slot)
	{
		if (equipment[slot].isEmpty())
			continue;
		bool guaranteed = equipmentDropChance[slot] > 1.0f;
		if ((hitByPlayer || guaranteed) && random.nextFloat() - looting * 0.01f < equipmentDropChance[slot])
		{
			ItemInstance drop = equipment[slot];
			if (!guaranteed && drop.getMaxDamage() > 0)
			{
				int_t limit = std::max<int_t>(drop.getMaxDamage() - 25, 1);
				int_t damage = drop.getMaxDamage() - random.nextInt(random.nextInt(limit) + 1);
				if (damage > limit)
					damage = limit;
				if (damage < 1)
					damage = 1;
				drop.itemDamage = damage;
			}
			spawnAtLocation(drop, 0.0f);
		}
	}
}

void Mob::populateDefaultEquipmentSlots()
{
	static const float ARMOR_CHANCE[] = {0.0f, 0.0f, 0.05f, 0.07f};
	int_t difficulty = std::max<int_t>(0, std::min<int_t>(3, level.difficulty));
	if (random.nextFloat() >= ARMOR_CHANCE[difficulty])
		return;
	int_t tier = random.nextInt(2);
	float stopChance = difficulty == 3 ? 0.1f : 0.25f;
	if (random.nextFloat() < 0.095f)
		++tier;
	if (random.nextFloat() < 0.095f)
		++tier;
	if (random.nextFloat() < 0.095f)
		++tier;
	for (int_t slot = 3; slot >= 0; --slot)
	{
		if (slot < 3 && random.nextFloat() < stopChance)
			break;
		if (getArmor(slot) == nullptr)
			if (Item *item = getArmorItemForSlot(slot + 1, tier))
				setEquipment(slot + 1, ItemInstance(item->getShiftedIndex(), 1, 0));
	}
}

void Mob::populateDefaultEquipmentEnchantments()
{
	static const float WEAPON_ENCHANTMENT_CHANCE[] = {0.0f, 0.0f, 0.1f, 0.2f};
	static const float ARMOR_ENCHANTMENT_CHANCE[] = {0.0f, 0.0f, 0.25f, 0.5f};
	int_t difficulty = std::max<int_t>(0, std::min<int_t>(3, level.difficulty));
	if (getEquipment(0) != nullptr && random.nextFloat() < WEAPON_ENCHANTMENT_CHANCE[difficulty])
		EnchantmentHelper::enchantItem(random, equipment[0], 5 + difficulty * random.nextInt(6));
	for (int_t slot = 0; slot < 4; ++slot)
		if (getArmor(slot) != nullptr && random.nextFloat() < ARMOR_ENCHANTMENT_CHANCE[difficulty])
			EnchantmentHelper::enchantItem(random, equipment[slot + 1], 5 + difficulty * random.nextInt(6));
}

namespace
{
	bool hasExtraData(const ItemInstance &stack)
	{
		return stack.isEnchanted() || !stack.customName.empty() || stack.displayColor >= 0 || !stack.lore.empty();
	}
}

void Mob::pickUpNearbyLoot()
{
	AABB *area = bb.grow(1.0, 0.0, 1.0);
	for (const auto &entity : level.getEntities(this, *area))
	{
		auto *itemEntity = dynamic_cast<EntityItem *>(entity.get());
		if (itemEntity == nullptr || itemEntity->removed || itemEntity->item.isEmpty())
			continue;
		const ItemInstance &found = itemEntity->item;
		int_t slot = getEquipmentSlotForItem(found);
		if (slot <= -1)
			continue;
		bool take = true;
		ItemInstance *current = getEquipment(slot);
		if (current != nullptr)
		{
			if (slot == 0)
			{
				auto *newSword = dynamic_cast<ItemSword *>(found.getItem());
				auto *oldSword = dynamic_cast<ItemSword *>(current->getItem());
				if (newSword != nullptr && oldSword == nullptr)
					take = true;
				else if (newSword != nullptr && oldSword != nullptr)
				{
					if (newSword->getDamage() == oldSword->getDamage())
						take = found.itemDamage > current->itemDamage || (hasExtraData(found) && !hasExtraData(*current));
					else
						take = newSword->getDamage() > oldSword->getDamage();
				}
				else
					take = false;
			}
			else
			{
				auto *newArmor = dynamic_cast<ItemArmor *>(found.getItem());
				auto *oldArmor = dynamic_cast<ItemArmor *>(current->getItem());
				if (newArmor != nullptr && oldArmor == nullptr)
					take = true;
				else if (newArmor != nullptr && oldArmor != nullptr)
				{
					if (newArmor->damageReduceAmount == oldArmor->damageReduceAmount)
						take = found.itemDamage > current->itemDamage || (hasExtraData(found) && !hasExtraData(*current));
					else
						take = newArmor->damageReduceAmount > oldArmor->damageReduceAmount;
				}
				else
					take = false;
			}
		}
		if (!take)
			continue;
		if (current != nullptr && random.nextFloat() - 0.1f < equipmentDropChance[slot])
			spawnAtLocation(*current, 0.0f);
		setEquipment(slot, found);
		equipmentDropChance[slot] = 2.0f;
		persistenceRequired = true;
		itemEntity->remove();
	}
}

bool Mob::hasCurrentTarget() const
{
	return lookingAt != nullptr;
}

std::shared_ptr<Entity> Mob::getCurrentTarget() const
{
	return lookingAt;
}

void Mob::handleEntityEvent(byte_t event)
{
	if (event == 2)
	{
		walkAnimSpeed = 1.5f;
		invulnerableTime = invulnerableDuration;
		hurtTime = hurtDuration = 10;
		hurtDir = 0.0f;
		jstring hurtSound = getHurtSound();
		if (!hurtSound.empty())
			level.playSoundAtEntity(*this, hurtSound, getSoundVolume(),
				getVoicePitch());
		hurt(nullptr, 0);
	}
	else if (event == 3)
	{
		jstring deathSound = getDeathSound();
		if (!deathSound.empty())
			level.playSoundAtEntity(*this, deathSound, getSoundVolume(),
				getVoicePitch());
		health = 0;
		die(nullptr);
	}
	else
	{
		Entity::handleEntityEvent(event);
	}
}

// --- status effects (b1.8 / 1.0) ---

void Mob::tickEffects()
{
	for (auto it = activeEffects.begin(); it != activeEffects.end();)
	{
		MobEffectInstance &effect = it->second;
		if (!effect.tick(*this) && !level.isOnline)
		{
			MobEffectInstance removed = effect;
			it = activeEffects.erase(it);
			onEffectRemoved(removed);
		}
		else
		{
			++it;
		}
	}

	if (effectsDirty)
	{
		if (activeEffects.empty())
		{
			effectColor = 0;
			effectsAmbient = false;
			setInvisible(false);
		}
		else
		{
			effectsAmbient = true;
			for (const auto &entry : activeEffects)
				effectsAmbient &= entry.second.isAmbient();
			setInvisible(hasEffect(MobEffect::invisibility));
			float r = 0.0f, g = 0.0f, b = 0.0f, count = 0.0f;
			for (const auto &entry : activeEffects)
			{
				MobEffect *effect = MobEffect::effects[entry.first];
				if (effect == nullptr)
					continue;
				int_t color = effect->getColor();
				for (int_t i = 0; i <= entry.second.getAmplifier(); ++i)
				{
					r += static_cast<float>((color >> 16) & 0xFF) / 255.0f;
					g += static_cast<float>((color >> 8) & 0xFF) / 255.0f;
					b += static_cast<float>(color & 0xFF) / 255.0f;
					count++;
				}
			}
			if (count > 0.0f)
				effectColor = static_cast<int_t>(r / count * 255.0f) << 16 | static_cast<int_t>(g / count * 255.0f) << 8 | static_cast<int_t>(b / count * 255.0f);
		}
		effectsDirty = false;
	}

	// 1.5.2: fewer swirls around an invisible mob, and fewer still for beacon effects
	bool swirl = !isInvisible() ? random.nextBoolean() : random.nextInt(15) == 0;
	if (effectsAmbient)
		swirl &= random.nextInt(5) == 0;
	if (effectColor > 0 && swirl)
	{
		double r = static_cast<double>((effectColor >> 16) & 0xFF) / 255.0;
		double g = static_cast<double>((effectColor >> 8) & 0xFF) / 255.0;
		double b = static_cast<double>(effectColor & 0xFF) / 255.0;
		level.addParticle(effectsAmbient ? u"mobSpellAmbient" : u"mobSpell",
			x + (random.nextDouble() - 0.5) * bbWidth,
			y + random.nextDouble() * bbHeight - heightOffset,
			z + (random.nextDouble() - 0.5) * bbWidth,
			r, g, b);
	}
}

bool Mob::hasEffect(const MobEffect &effect) const
{
	return activeEffects.find(effect.id) != activeEffects.end();
}

const MobEffectInstance *Mob::getEffect(const MobEffect &effect) const
{
	auto it = activeEffects.find(effect.id);
	return it != activeEffects.end() ? &it->second : nullptr;
}

void Mob::addEffect(const MobEffectInstance &effect)
{
	if (!canBeAffected(effect))
		return;
	auto it = activeEffects.find(effect.getId());
	if (it != activeEffects.end())
	{
		it->second.update(effect);
		onEffectUpdated(it->second);
	}
	else
	{
		activeEffects[effect.getId()] = effect;
		onEffectAdded(effect);
	}
}

void Mob::removeEffect(int_t id)
{
	auto it = activeEffects.find(id);
	if (it == activeEffects.end())
		return;
	MobEffectInstance removed = it->second;
	activeEffects.erase(it);
	onEffectRemoved(removed);
}

void Mob::removeAllEffects()
{
	while (!activeEffects.empty())
		removeEffect(activeEffects.begin()->first);
}

bool Mob::canBeAffected(const MobEffectInstance &effect)
{
	if (isUndead())
	{
		int_t id = effect.getId();
		if (id == MobEffect::regeneration.id || id == MobEffect::poison.id)
			return false;
	}
	return true;
}

bool Mob::hurtByWither(int_t dmg)
{
	// DamageSource.WITHER bypasses armour but is not magic
	hurtBypassesArmor = true;
	bool result = hurt(nullptr, dmg);
	hurtBypassesArmor = false;
	return result;
}

bool Mob::hurtByMagic(Entity *source, int_t dmg)
{
	hurtBypassesArmor = true;
	hurtIsMagic = true;
	bool result = hurt(source, dmg);
	hurtIsMagic = false;
	hurtBypassesArmor = false;
	return result;
}

bool Mob::hurtByFire(int_t dmg)
{
	if (hasEffect(MobEffect::fireResistance))
		return false;
	Entity::damageKind = static_cast<int_t>(DamageKind::FIRE);
	bool result = hurt(nullptr, dmg);
	Entity::damageKind = 0;
	return result;
}

int_t Mob::applyEffectDamageReduction(int_t dmg)
{
	const MobEffectInstance *resistance = getEffect(MobEffect::damageResistance);
	if (resistance == nullptr)
		return dmg;
	int_t reduction = (resistance->getAmplifier() + 1) * 5;
	int_t total = dmg * (25 - reduction) + effectDamageSpill;
	effectDamageSpill = total % 25;
	return total / 25;
}

float Mob::getSpeedModifier()
{
	float modifier = 1.0f;
	if (const MobEffectInstance *speed = getEffect(MobEffect::movementSpeed))
		modifier *= 1.0f + 0.2f * static_cast<float>(speed->getAmplifier() + 1);
	if (const MobEffectInstance *slow = getEffect(MobEffect::movementSlowdown))
		modifier *= 1.0f - 0.15f * static_cast<float>(slow->getAmplifier() + 1);
	return modifier;
}

std::shared_ptr<Mob> Mob::getAttackTarget() const
{
	return attackTargetMob.lock();
}

std::shared_ptr<Mob> Mob::getLastHurtByMob() const
{
	return lastHurtByMob.lock();
}

void Mob::setLastHurtByMob(const std::shared_ptr<Mob> &mob)
{
	lastHurtByMob = mob;
	lastHurtByMobTime = mob != nullptr ? 100 : 0;
}

// 1.5.2 MobEntity.getArmSwingDuration
int_t Mob::getArmSwingDuration()
{
	if (const MobEffectInstance *haste = getEffect(MobEffect::digSpeed))
		return 6 - (1 + haste->getAmplifier());
	if (const MobEffectInstance *fatigue = getEffect(MobEffect::digSlowdown))
		return 6 + (1 + fatigue->getAmplifier()) * 2;
	return 6;
}

void Mob::swingArm()
{
	if (!armSwinging || armSwingTicks >= getArmSwingDuration() / 2 || armSwingTicks < 0)
	{
		armSwingTicks = -1;
		armSwinging = true;
	}
}

void Mob::updateArmSwing()
{
	int_t duration = getArmSwingDuration();
	if (armSwinging)
	{
		if (++armSwingTicks >= duration)
		{
			armSwingTicks = 0;
			armSwinging = false;
		}
	}
	else
	{
		armSwingTicks = 0;
	}
	attackAnim = static_cast<float>(armSwingTicks) / static_cast<float>(duration);
}
