#include "world/entity/player/Player.h"
#include "world/item/enchantment/Enchantment.h"

#include "nbt/ListTag.h"
#include "util/Mth.h"
#include "world/entity/item/EntityItem.h"
#include "world/entity/item/EntityBoat.h"
#include "world/entity/item/EntityMinecart.h"
#include "world/entity/animal/Pig.h"
#include "world/entity/monster/Monster.h"
#include "world/entity/projectile/EntityArrow.h"
#include "world/inventory/Container.h"
#include "world/inventory/ContainerMenus.h"
#include "world/inventory/EnderChestInventory.h"
#include "world/level/Level.h"
#include "world/level/material/Material.h"
#include "world/level/material/LiquidMaterial.h"
#include "world/level/tile/Tile.h"
#include "world/level/tile/BedTile.h"
#include "world/stats/AchievementList.h"
#include "world/stats/Achievement.h"
#include "world/stats/StatBase.h"
#include "world/stats/StatList.h"
#include "world/phys/Vec3.h"
#include "world/item/Items.h"
#include "world/item/Item.h"
#include "java/Math.h"

Player::Player(Level &level) : Mob(level), enderChestInventory(std::make_shared<EnderChestInventory>())
{
	inventorySlots = std::make_shared<ContainerPlayer>(inventory, !level.isOnline);
	craftingInventory = inventorySlots;
	dataWatcher.addObject(16, static_cast<byte_t>(0));
	heightOffset = 1.62f;
	moveTo(level.xSpawn + 0.5, level.ySpawn + 1, level.zSpawn + 0.5, 0.0f, 0.0f);
	health = 20;
	modelName = u"humanoid";
	rotOffs = 180.0f;
	flameTime = 20;
	textureName = u"/mob/char.png";
}

void Player::feed(int_t food, float saturationModifier)
{
	foodLevel = std::min(std::max(foodLevel + food, 0), 20);
	foodSaturationLevel = std::min(std::max(foodSaturationLevel + (float)food * saturationModifier * 2.0f, 0.0f), (float)foodLevel);
}

// 1.5.2 PlayerEntity.increaseXp
void Player::increaseXp(int_t amount)
{
	score += amount;
	int_t room = 0x7FFFFFFF - totalExperience;
	if (amount > room)
		amount = room;
	experienceProgress += static_cast<float>(amount) / static_cast<float>(getXpNeededForNextLevel());
	totalExperience += amount;
	while (experienceProgress >= 1.0f)
	{
		experienceProgress = (experienceProgress - 1.0f) * static_cast<float>(getXpNeededForNextLevel());
		giveExperienceLevels(1);
		experienceProgress /= static_cast<float>(getXpNeededForNextLevel());
	}
}

void Player::giveExperienceLevels(int_t levels)
{
	experienceLevel += levels;
	if (experienceLevel < 0)
	{
		experienceLevel = 0;
		experienceProgress = 0.0f;
		totalExperience = 0;
	}
	if (levels > 0 && experienceLevel % 5 == 0 && static_cast<float>(lastLevelUpTime) < static_cast<float>(tickCount) - 100.0f)
	{
		float volume = experienceLevel > 30 ? 1.0f : static_cast<float>(experienceLevel) / 30.0f;
		level.playSoundAtEntity(*this, u"random.levelup", volume * 0.75f, 1.0f);
		lastLevelUpTime = tickCount;
	}
}

void Player::withdrawExperienceLevels(int_t levels)
{
	giveExperienceLevels(-levels);
}

void Player::addExhaustion(float exhaustion)
{
	if (abilities.invulnerable)
		return;
	if (level.difficulty > 0 && !level.isOnline)
	{
		foodExhaustionLevel = std::min(foodExhaustionLevel + exhaustion, 40.0f);
	}
}

void Player::prepareCustomTextures()
{
	cloakTexture = u"http://s3.amazonaws.com/MinecraftCloaks/" + name + u".png";
	customTextureUrl2 = cloakTexture;
}

void Player::tick()
{
	if (sleeping)
	{
		sleepTimer++;
		if (sleepTimer > 100)
			sleepTimer = 100;

		if (!level.isOnline)
		{
			if (!isInBed())
				wakeUpPlayer(true, true, false);
			else if (level.isDay())
				wakeUpPlayer(false, true, true);
		}
	}
	else if (sleepTimer > 0)
	{
		sleepTimer++;
		if (sleepTimer >= 110)
			sleepTimer = 0;
	}

	if (takeXpDelay > 0)
		takeXpDelay--;

	if (usingItem)
	{
		ItemInstance *selected = getSelectedItem();
		if (selected == nullptr || selected->isEmpty() || inventory.currentItem != useItemSlot || selected->itemID != useItemId)
		{
			stopUsingItem();
		}
		else
		{
			if (useItemDuration <= 25 && useItemDuration % 4 == 0)
				spawnItemUseEffects(*selected, 5);
			if (--useItemDuration == 0 && !level.isOnline)
				completeUsingItem();
		}
	}

	Mob::tick();
	if (!level.isOnline && craftingInventory != nullptr && !craftingInventory->canUse(*this))
	{
		closeContainer();
		craftingInventory = inventorySlots;
	}

	xCloakO = xCloak;
	yCloakO = yCloak;
	zCloakO = zCloak;

	double dx = x - xCloak;
	double dy = y - yCloak;
	double dz = z - zCloak;
	constexpr double maxDelta = 10.0;

	if (dx > maxDelta || dx < -maxDelta)
		xCloakO = xCloak = x;
	if (dy > maxDelta || dy < -maxDelta)
		yCloakO = yCloak = y;
	if (dz > maxDelta || dz < -maxDelta)
		zCloakO = zCloak = z;

	xCloak += dx * 0.25;
	yCloak += dy * 0.25;
	zCloak += dz * 0.25;
	addStat(*StatList::minutesPlayedStat, 1);
	if (riding == nullptr)
		hasMinecartStart = false;
}

Player::SleepStatus Player::sleepInBedAt(int_t bx, int_t by, int_t bz)
{
	if (!level.isOnline)
	{
		if (sleeping || !isAlive())
			return SleepStatus::OTHER_PROBLEM;

		if (!level.dimension->mayRespawn())
			return SleepStatus::NOT_POSSIBLE_HERE;

		if (level.isDay())
			return SleepStatus::NOT_POSSIBLE_NOW;

		if (Mth::abs(static_cast<float>(x - bx)) > 3.0f || Mth::abs(static_cast<float>(y - by)) > 2.0f || Mth::abs(static_cast<float>(z - bz)) > 3.0f)
			return SleepStatus::TOO_FAR_AWAY;
	}

	setSize(0.2f, 0.2f);
	heightOffset = 0.2f;

	if (level.hasChunkAt(bx, by, bz))
	{
		int_t data = level.getData(bx, by, bz);
		int_t dir = data & 3;
		float offX = 0.5f;
		float offZ = 0.5f;
		switch (dir)
		{
			case 0: offZ = 0.9f; break;
			case 1: offX = 0.1f; break;
			case 2: offZ = 0.1f; break;
			case 3: offX = 0.9f; break;
		}

		bedViewX = 0.0f;
		bedViewZ = 0.0f;
		switch (dir)
		{
			case 0: bedViewZ = -1.8f; break;
			case 1: bedViewX = 1.8f; break;
			case 2: bedViewZ = 1.8f; break;
			case 3: bedViewX = -1.8f; break;
		}

		setPos(bx + offX, by + 15.0f / 16.0f, bz + offZ);
	}
	else
	{
		setPos(bx + 0.5f, by + 15.0f / 16.0f, bz + 0.5f);
	}

	sleeping = true;
	sleepTimer = 0;
	bedX = bx;
	bedY = by;
	bedZ = bz;
	xd = yd = zd = 0.0;

	if (!level.isOnline)
		level.updateAllPlayersSleepingFlag();

	return SleepStatus::OK;
}

void Player::wakeUpPlayer(bool immediately, bool updateSleepFlag, bool setSpawn)
{
	setSize(0.6f, 1.8f);
	resetHeight();

	int_t wx = bedX, wy = bedY, wz = bedZ;
	if (wy != 0 && level.getTile(wx, wy, wz) == Tile::bed.id)
	{
		BedTile::setBedOccupied(level, wx, wy, wz, false);
	}

	if (wy != 0)
	{
		int_t data = level.getData(wx, wy, wz);
		int_t dir = data & 3;
		int_t foundX = wx, foundY = wy, foundZ = wz;
		bool found = false;
		for (int_t step = 0; step <= 1; step++)
		{
			int_t sx = wx - BedTile::headBlockToFootBlockMap[dir][0] * step - 1;
			int_t sz = wz - BedTile::headBlockToFootBlockMap[dir][1] * step - 1;
			for (int_t dx = 0; dx <= 2; dx++)
			{
				for (int_t dz = 0; dz <= 2; dz++)
				{
					int_t cx = sx + dx;
					int_t cz = sz + dz;
					if (level.isBlockNormalCube(cx, wy - 1, cz) && level.isEmptyTile(cx, wy, cz) && level.isEmptyTile(cx, wy + 1, cz))
					{
						foundX = cx;
						foundY = wy;
						foundZ = cz;
						found = true;
						break;
					}
				}
				if (found) break;
			}
			if (found) break;
		}
		if (!found)
		{
			foundX = wx;
			foundY = wy + 1;
			foundZ = wz;
		}
		setPos(foundX + 0.5f, foundY + heightOffset + 0.1f, foundZ + 0.5f);
	}

	sleeping = false;
	if (!level.isOnline && updateSleepFlag)
		level.updateAllPlayersSleepingFlag();

	if (immediately)
		sleepTimer = 0;
	else
		sleepTimer = 100;
}

bool Player::isInBed() const
{
	return level.getTile(bedX, bedY, bedZ) == Tile::bed.id;
}

float Player::getBedOrientationInDegrees() const
{
	if (bedY != 0)
	{
		int_t data = level.getData(bedX, bedY, bedZ);
		int_t dir = data & 3;
		switch (dir)
		{
			case 0: return 90.0f;
			case 1: return 0.0f;
			case 2: return 270.0f;
			case 3: return 180.0f;
		}
	}
	return 0.0f;
}

void Player::closeContainer()
{
	craftingInventory = inventorySlots;
}

void Player::resetHeight()
{
	heightOffset = 1.62f;
}

void Player::rideTick()
{
	double oldX = x;
	double oldY = y;
	double oldZ = z;
	Mob::rideTick();
	oBob = bob;
	bob = 0.0f;

	if (riding != nullptr)
	{
		int_t distance = static_cast<int_t>(std::round(Mth::sqrt((x - oldX) * (x - oldX) + (y - oldY) * (y - oldY) + (z - oldZ) * (z - oldZ)) * 100.0f));
		if (distance > 0)
		{
			if (dynamic_cast<EntityMinecart *>(riding.get()) != nullptr)
			{
				addStat(*StatList::distanceByMinecartStat, distance);
				int_t currentX = Mth::floor(x);
				int_t currentY = Mth::floor(y);
				int_t currentZ = Mth::floor(z);
				if (!hasMinecartStart)
				{
					hasMinecartStart = true;
					minecartStartX = currentX;
					minecartStartY = currentY;
					minecartStartZ = currentZ;
				}
				else
				{
					double dx = currentX - minecartStartX;
					double dy = currentY - minecartStartY;
					double dz = currentZ - minecartStartZ;
					if (dx * dx + dy * dy + dz * dz >= 1000.0)
						addStat(*AchievementList::onARail, 1);
				}
			}
			else if (dynamic_cast<EntityBoat *>(riding.get()) != nullptr)
				addStat(*StatList::distanceByBoatStat, distance);
			else if (dynamic_cast<Pig *>(riding.get()) != nullptr)
				addStat(*StatList::distanceByPigStat, distance);
		}
	}
}

void Player::resetPos()
{
	heightOffset = 1.62f;
	setSize(0.6f, 1.8f);
	Mob::resetPos();
	health = 20;
	deathTime = 0;
}

void Player::updateAi()
{
	if (swinging)
	{
		if (++swingTime == SWING_DURATION)
		{
			swingTime = 0;
			swinging = false;
		}
	}
	else
	{
		swingTime = 0;
	}

	attackAnim = swingTime / static_cast<float>(SWING_DURATION);
}

void Player::aiStep()
{
	if (pressedJumpTwiceTimer > 0)
		pressedJumpTwiceTimer--;
	// 1.0: sprinting adds 30% to ground and air control
	landSpeed = 0.1f;
	flyingSpeed = 0.02f;
	if (isSprinting)
	{
		landSpeed += 0.1f * 0.3f;
		flyingSpeed += 0.02f * 0.3f;
	}
	if (onFire > 0 && abilities.invulnerable)
		onFire = 0;
	if (level.difficulty == 0 && health < MAX_HEALTH && (tickCount % 20) * 12 == 0)
		heal(1);
	if (level.difficulty == 0 && foodLevel < 20 && tickCount % 20 == 0)
		foodLevel++;

	if (!level.isOnline)
	{
		if (foodExhaustionLevel > 4.0f)
		{
			foodExhaustionLevel -= 4.0f;
			if (foodSaturationLevel > 0.0f)
				foodSaturationLevel = std::max(foodSaturationLevel - 1.0f, 0.0f);
			else
				foodLevel = std::max(foodLevel - 1, 0);
		}

		if (foodLevel >= 18 && health < MAX_HEALTH && health > 0)
		{
			foodTickTimer++;
			if (foodTickTimer >= 80)
			{
				heal(1);
				addExhaustion(3.0f);
				foodTickTimer = 0;
			}
		}
		else if (foodLevel <= 0)
		{
			foodTickTimer++;
			if (foodTickTimer >= 80)
			{
				if (health > 10 || (level.difficulty >= 2 && health > 1) || (level.difficulty >= 3 && health > 0))
				{
					hurt(nullptr, 1);
				}
				foodTickTimer = 0;
			}
		}
		else
		{
			foodTickTimer = 0;
		}

	}

	inventory.tick();
	oBob = bob;
	Mob::aiStep();

	float targetBob = Mth::sqrt(xd * xd + zd * zd);
	float targetTilt = static_cast<float>(std::atan(-yd * 0.2f)) * 15.0f;

	if (targetBob > 0.1f)
		targetBob = 0.1f;
	if (!onGround || health <= 0)
		targetBob = 0.0f;
	if (onGround || health <= 0)
		targetTilt = 0.0f;

	bob += (targetBob - bob) * 0.4f;
	tilt += (targetTilt - tilt) * 0.8f;

	if (health > 0)
	{
		auto &es = level.getEntities(this, *bb.grow(1.0, 0.0, 1.0));
		for (const auto &e : es)
		{
			if (!e->removed)
				touch(*e);
		}
	}
}

void Player::touch(Entity &e)
{
	e.playerTouch(*this);
}

void Player::swing()
{
	swingTime = -1;
	swinging = true;
}

void Player::attack(const std::shared_ptr<Entity> &entity)
{
	int_t attackDamage = inventory.getAttackDamage(*entity);
	if (const MobEffectInstance *strength = getEffect(MobEffect::damageBoost))
		attackDamage += 3 << strength->getAmplifier();
	if (const MobEffectInstance *weak = getEffect(MobEffect::weakness))
		attackDamage -= 2 << weak->getAmplifier();
	Mob *target = dynamic_cast<Mob *>(entity.get());
	int_t knockback = 0;
	int_t enchantBonus = 0;
	if (target != nullptr)
	{
		enchantBonus = EnchantmentHelper::getDamageBonus(inventory, *target);
		knockback += EnchantmentHelper::getKnockbackBonus(inventory);
	}
	if (isSprinting)
		knockback++;
	if (attackDamage <= 0 && enchantBonus <= 0)
		return;

	// b1.8 critical hit: hitting while falling
	bool critical = fallDistance > 0.0f && !onGround && !onLadder() && !isInWater() &&
		!hasEffect(MobEffect::blindness) && riding == nullptr && target != nullptr;
	if (critical)
		attackDamage += random.nextInt(attackDamage / 2 + 2);
	attackDamage += enchantBonus;

	bool damaged = entity->hurt(this, attackDamage);
	if (damaged)
	{
		// 1.5.2 setLastAttackedMob: a tamed wolf goes after what its owner hits
		setLastHurtMob(std::dynamic_pointer_cast<Mob>(level.getEntityRef(*entity)));
		if (knockback > 0)
		{
			entity->push(-Mth::sin(yRot * Mth::PI / 180.0f) * knockback * 0.5f, 0.1, Mth::cos(yRot * Mth::PI / 180.0f) * knockback * 0.5f);
			xd *= 0.6;
			zd *= 0.6;
			isSprinting = false;
		}
		if (critical)
		{
			for (int_t burst = 0; burst < 3; ++burst)
			{
				for (int_t i = 0; i < 16; ++i)
				{
					double ox = random.nextFloat() * 2.0f - 1.0f;
					double oy = random.nextFloat() * 2.0f - 1.0f;
					double oz = random.nextFloat() * 2.0f - 1.0f;
					if (ox * ox + oy * oy + oz * oz > 1.0)
						continue;
					level.addParticle(u"crit",
						entity->x + ox * entity->bbWidth / 4.0,
						entity->bb.y0 + entity->bbHeight / 2.0f + oy * entity->bbHeight / 4.0,
						entity->z + oz * entity->bbWidth / 4.0,
						ox, oy + 0.2, oz);
				}
			}
		}
	}

	ItemInstance *selected = getSelectedItem();
	if (selected != nullptr && target != nullptr)
	{
		selected->hurtEnemy(*entity, *this);
		if (selected->isEmpty())
			removeSelectedItem();
	}
	if (damaged && enchantBonus > 0)
	{
		// 1.0 addEnchantedCritParticles
		for (int_t burst = 0; burst < 3; ++burst)
			for (int_t i = 0; i < 16; ++i)
			{
				double ox = random.nextFloat() * 2.0f - 1.0f;
				double oy = random.nextFloat() * 2.0f - 1.0f;
				double oz = random.nextFloat() * 2.0f - 1.0f;
				if (ox * ox + oy * oy + oz * oz > 1.0)
					continue;
				level.addParticle(u"magicCrit", entity->x + ox * entity->bbWidth / 4.0,
					entity->bb.y0 + entity->bbHeight / 2.0f + oy * entity->bbHeight / 4.0,
					entity->z + oz * entity->bbWidth / 4.0, ox, oy + 0.2, oz);
			}
	}
	if (target != nullptr)
	{
		addStat(*StatList::damageDealtStat, attackDamage);
		int_t fire = EnchantmentHelper::getFireAspect(inventory);
		if (fire > 0)
			entity->onFire = fire * 4 * 20;
	}
	if (damaged && attackDamage >= 18)
		triggerAchievement(*AchievementList::overkill);
	addExhaustion(0.3f);
}

void Player::respawn()
{
}

void Player::triggerAchievement(const StatBase &stat)
{
	addStat(stat, 1);
}

void Player::addStat(const StatBase &stat, int_t amount)
{
}

float Player::getDestroySpeed(Tile &tile)
{
	float speed = inventory.getDestroySpeed(tile);
	int_t efficiency = EnchantmentHelper::getDiggingBonus(inventory);
	if (efficiency > 0 && inventory.canDestroySpecial(tile))
		speed += static_cast<float>(efficiency * efficiency + 1);
	if (const MobEffectInstance *haste = getEffect(MobEffect::digSpeed))
		speed *= 1.0f + static_cast<float>(haste->getAmplifier() + 1) * 0.2f;
	if (const MobEffectInstance *fatigue = getEffect(MobEffect::digSlowdown))
		speed *= 1.0f - static_cast<float>(fatigue->getAmplifier() + 1) * 0.2f;
	if (isUnderLiquid(static_cast<const Material &>(Material::water)) && !EnchantmentHelper::hasWaterWorkerBonus(inventory))
		speed /= 5.0f;
	if (!onGround)
		speed /= 5.0f;
	return speed;
}

bool Player::canDestroy(Tile &tile)
{
	return inventory.canDestroySpecial(tile);
}

void Player::readAdditionalSaveData(CompoundTag &tag)
{
	Mob::readAdditionalSaveData(tag);
	experienceProgress = tag.getFloat(u"XpP");
	experienceLevel = tag.getInt(u"XpLevel");
	totalExperience = tag.getInt(u"XpTotal");
	dimension = tag.getInt(u"Dimension");
	if (auto ender = tag.getList(u"EnderItems"))
		enderChestInventory->load(*ender);
	if (tag.contains(u"abilities"))
	{
		auto ab = tag.getCompound(u"abilities");
		abilities.invulnerable = ab->getBoolean(u"invulnerable");
		abilities.flying = ab->getBoolean(u"flying");
		abilities.mayfly = ab->getBoolean(u"mayfly");
		abilities.instabuild = ab->getBoolean(u"instabuild");
	}
	else if (tag.getInt(u"GameType") == 1)
	{
		// saves from the old /gamemode command
		abilities.invulnerable = abilities.mayfly = abilities.instabuild = true;
	}
	auto inventoryTag = tag.getList(u"Inventory");
	if (inventoryTag != nullptr)
		inventory.load(*inventoryTag);
	if (tag.contains(u"SpawnX") && tag.contains(u"SpawnY") && tag.contains(u"SpawnZ"))
	{
		playerSpawnPosition = std::make_unique<TilePos>(
			tag.getInt(u"SpawnX"), tag.getInt(u"SpawnY"), tag.getInt(u"SpawnZ"));
	}
	else
	{
		playerSpawnPosition.reset();
	}

	sleeping = tag.getBoolean(u"Sleeping");
	sleepTimer = tag.getShort(u"SleepTimer");

	if (tag.contains(u"foodLevel"))
	{
		foodLevel = tag.getInt(u"foodLevel");
		foodTickTimer = tag.getInt(u"foodTickTimer");
		foodExhaustionLevel = tag.getFloat(u"foodExhaustionLevel");
		foodSaturationLevel = tag.getFloat(u"foodSaturationLevel");
	}
	if (tag.contains(u"hungerEffectTimer"))
	{
		// old saves stored the rotten flesh hunger as a plain timer
		int_t legacyHunger = tag.getInt(u"hungerEffectTimer");
		if (legacyHunger > 0)
			addEffect(MobEffectInstance(MobEffect::hunger.id, legacyHunger, 0));
	}

	if (sleeping)
	{
		bedX = Mth::floor(x);
		bedY = Mth::floor(y);
		bedZ = Mth::floor(z);
	}
}

void Player::addAdditionalSaveData(CompoundTag &tag)
{
	Mob::addAdditionalSaveData(tag);
	tag.putFloat(u"XpP", experienceProgress);
	tag.putInt(u"XpLevel", experienceLevel);
	tag.putInt(u"XpTotal", totalExperience);
	tag.putInt(u"Dimension", dimension);
	tag.put(u"EnderItems", enderChestInventory->save());
	auto ab = std::make_shared<CompoundTag>();
	ab->putBoolean(u"invulnerable", abilities.invulnerable);
	ab->putBoolean(u"flying", abilities.invulnerable); // 1.0 writes invulnerable here too
	ab->putBoolean(u"mayfly", abilities.mayfly);
	ab->putBoolean(u"instabuild", abilities.instabuild);
	tag.put(u"abilities", ab);
	auto inventoryTag = std::make_shared<ListTag>();
	inventory.save(*inventoryTag);
	tag.put(u"Inventory", inventoryTag);
	if (playerSpawnPosition != nullptr)
	{
		tag.putInt(u"SpawnX", playerSpawnPosition->x);
		tag.putInt(u"SpawnY", playerSpawnPosition->y);
		tag.putInt(u"SpawnZ", playerSpawnPosition->z);
	}

	tag.putBoolean(u"Sleeping", sleeping);
	tag.putShort(u"SleepTimer", static_cast<short_t>(sleepTimer));
	tag.putInt(u"foodLevel", foodLevel);
	tag.putInt(u"foodTickTimer", foodTickTimer);
	tag.putFloat(u"foodExhaustionLevel", foodExhaustionLevel);
	tag.putFloat(u"foodSaturationLevel", foodSaturationLevel);
}

const TilePos *Player::getPlayerSpawnPosition() const
{
	return playerSpawnPosition.get();
}

void Player::setPlayerSpawnPosition(const TilePos *position)
{
	if (position == nullptr)
		playerSpawnPosition.reset();
	else
		playerSpawnPosition = std::make_unique<TilePos>(*position);
}

float Player::getHeadHeight()
{
	return 0.12f;
}

double Player::getRidingHeight()
{
	return heightOffset - 0.5;
}

void Player::die(Entity *source)
{
	Mob::die(source);
	setSize(0.2f, 0.2f);
	setPos(x, y, z);
	yd = 0.1f;
	inventory.dropAll();
	if (source != nullptr)
	{
		float angle = (hurtDir + yRot) * Mth::DEGRAD;
		xd = -Mth::cos(angle) * 0.1f;
		zd = -Mth::sin(angle) * 0.1f;
	}
	else
	{
		xd = 0.0;
		zd = 0.0;
	}
	heightOffset = 0.1f;
	addStat(*StatList::deathsStat, 1);
}

bool Player::hurt(Entity *source, int_t dmg)
{
	if (abilities.invulnerable && !takingOutOfWorldDamage)
		return false;
	noActionTime = 0;

	if (health <= 0)
		return false;
	if (dynamic_cast<Monster *>(source) != nullptr || dynamic_cast<EntityArrow *>(source) != nullptr)
	{
		if (level.difficulty == 0)
			dmg = 0;
		else if (level.difficulty == 1)
			dmg = dmg / 3 + 1;
		else if (level.difficulty == 3)
			dmg = dmg * 3 / 2;
	}

	if (dmg == 0)
		return false;
	addStat(*StatList::damageTakenStat, dmg);
	return Mob::hurt(source, dmg);
}

void Player::actuallyHurt(int_t dmg)
{
	if (!hurtBypassesArmor && isBlocking())
		dmg = (1 + dmg) >> 1;
	if (!hurtBypassesArmor)
	{
		int_t armorValue = 25 - inventory.getArmorValue();
		int_t totalDamage = dmg * armorValue + dmgSpill;
		inventory.hurtArmor(dmg);
		dmg = totalDamage / 25;
		dmgSpill = totalDamage % 25;
	}
	if (dmg > 0)
	{
		// 1.0 damageAfterEffectsAndEnchantments: protection enchantments on the armor
		int_t protection = EnchantmentHelper::getDamageProtection(inventory, static_cast<DamageKind>(Entity::damageKind), Entity::damageProjectile != nullptr);
		if (protection > 20)
			protection = 20;
		if (protection > 0)
		{
			int_t total = dmg * (25 - protection) + enchantSpill;
			dmg = total / 25;
			enchantSpill = total % 25;
		}
	}
	Mob::actuallyHurt(dmg);
}

void Player::interact(const std::shared_ptr<Entity> &entity)
{
	if (entity->interact(*this))
		return;

	ItemInstance *selected = getSelectedItem();
	if (selected != nullptr)
	{
		if (Mob *mob = dynamic_cast<Mob *>(entity.get()))
		{
			selected->saddleEntity(*mob);
			if (selected->isEmpty())
				removeSelectedItem();
		}
	}
}

void Player::take(Entity &entity, int_t count)
{
}

ItemInstance *Player::getUseItem()
{
	if (!usingItem)
		return nullptr;
	ItemInstance *selected = getSelectedItem();
	if (selected == nullptr || selected->isEmpty() || selected->itemID != useItemId)
		return nullptr;
	return selected;
}

int_t Player::getTicksUsingItem()
{
	ItemInstance *item = getUseItem();
	return item != nullptr ? item->getUseDuration() - useItemDuration : 0;
}

void Player::startUsingItem(ItemInstance &stack, int_t duration)
{
	if (usingItem && useItemSlot == inventory.currentItem && useItemId == stack.itemID)
		return;
	usingItem = true;
	useItemSlot = inventory.currentItem;
	useItemId = stack.itemID;
	useItemDuration = duration;
}

void Player::releaseUsingItem()
{
	ItemInstance *item = getUseItem();
	int_t remaining = useItemDuration;
	stopUsingItem();
	if (item != nullptr)
	{
		item->releaseUsing(level, *this, remaining);
		if (item->isEmpty())
			removeSelectedItem();
	}
}

void Player::stopUsingItem()
{
	usingItem = false;
	useItemSlot = -1;
	useItemId = -1;
	useItemDuration = 0;
}

bool Player::isBlocking()
{
	ItemInstance *item = getUseItem();
	return item != nullptr && item->getUseAnimation() == UseAnim::BLOCK;
}

void Player::completeUsingItem()
{
	ItemInstance *item = getUseItem();
	if (item != nullptr)
	{
		spawnItemUseEffects(*item, 16);
		item->useTimeDepleted(level, *this);
		if (item->isEmpty())
			removeSelectedItem();
	}
	stopUsingItem();
}

void Player::spawnItemUseEffects(ItemInstance &stack, int_t particles)
{
	UseAnim anim = stack.getUseAnimation();
	if (anim == UseAnim::DRINK)
		level.playSoundAtEntity(*this, u"random.drink", 0.5f, level.random.nextFloat() * 0.1f + 0.9f);
	if (anim != UseAnim::EAT)
		return;

	float yaw = -yRot * Mth::PI / 180.0f;
	float pitch = -xRot * Mth::PI / 180.0f;
	for (int_t i = 0; i < particles; ++i)
	{
		Vec3 *dir = Vec3::newTemp((static_cast<double>(random.nextFloat()) - 0.5) * 0.1, Math::random() * 0.1 + 0.1, 0.0);
		dir->xRot(pitch);
		dir->yRot(yaw);
		Vec3 *pos = Vec3::newTemp((static_cast<double>(random.nextFloat()) - 0.5) * 0.3, static_cast<double>(-random.nextFloat()) * 0.6 - 0.3, 0.6);
		pos->xRot(pitch);
		pos->yRot(yaw);
		level.addParticle(u"iconcrack_" + String::toString(stack.itemID), x + pos->x, y + getHeadHeight() + pos->y, z + pos->z,
			dir->x, dir->y + 0.05, dir->z);
	}
	level.playSoundAtEntity(*this, u"random.eat", 0.5f + 0.5f * static_cast<float>(random.nextInt(2)),
		(random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
}

int_t Player::getItemIcon(ItemInstance &stack)
{
	int_t icon = stack.getIcon();
	if (usingItem && Items::bow != nullptr && stack.itemID == Items::bow->getShiftedIndex() && stack.itemID == useItemId)
	{
		int_t ticks = stack.getUseDuration() - useItemDuration;
		if (ticks >= 18)
			return 133;
		if (ticks > 13)
			return 117;
		if (ticks > 0)
			return 101;
	}
	return icon;
}

ItemInstance *Player::getSelectedItem()
{
	return inventory.getSelected();
}

void Player::removeSelectedItem()
{
	inventory.setItem(inventory.currentItem, ItemInstance());
}

void Player::drop()
{
	ItemInstance selected = inventory.removeItem(inventory.currentItem, 1);
	if (!selected.isEmpty())
		drop(selected, false);
}

void Player::drop(ItemInstance &stack)
{
	drop(stack, false);
}

void Player::drop(ItemInstance &stack, bool randomSpread)
{
	if (stack.isEmpty())
		return;

	double dropY = y - 0.3f + getHeadHeight();
	auto itemEntity = std::make_shared<EntityItem>(level, x, dropY, z, stack);
	itemEntity->throwTime = 40;

	if (randomSpread)
	{
		float spread = random.nextFloat() * 0.5f;
		float angle = random.nextFloat() * Mth::PI * 2.0f;
		itemEntity->xd = -Mth::sin(angle) * spread;
		itemEntity->zd = Mth::cos(angle) * spread;
		itemEntity->yd = 0.2f;
	}
	else
	{
		float speed = 0.3f;
		float yRotRad = yRot * Mth::DEGRAD;
		float xRotRad = xRot * Mth::DEGRAD;
		itemEntity->xd = -Mth::sin(yRotRad) * Mth::cos(xRotRad) * speed;
		itemEntity->zd = Mth::cos(yRotRad) * Mth::cos(xRotRad) * speed;
		itemEntity->yd = -Mth::sin(xRotRad) * speed + 0.1f;
		speed = 0.02f;
		float randomAngle = random.nextFloat() * Mth::PI * 2.0f;
		speed *= random.nextFloat();
		itemEntity->xd += Mth::cos(randomAngle) * speed;
		itemEntity->yd += (random.nextFloat() - random.nextFloat()) * 0.1f;
		itemEntity->zd += Mth::sin(randomAngle) * speed;
	}

	reallyDrop(itemEntity);
	addStat(*StatList::dropStat, 1);
}

void Player::reallyDrop(std::shared_ptr<EntityItem> itemEntity)
{
	level.addEntity(itemEntity);
}

void Player::awardKillScore(Entity &source, int_t score)
{
	Mob::awardKillScore(source, score);
	if (dynamic_cast<Player *>(&source) != nullptr)
		addStat(*StatList::playerKillsStat, 1);
	else
		addStat(*StatList::mobKillsStat, 1);
	if (dynamic_cast<Monster *>(&source) != nullptr)
		triggerAchievement(*AchievementList::killEnemy);
}

void Player::jumpFromGround()
{
	Mob::jumpFromGround();
	addStat(*StatList::jumpStat, 1);
	addExhaustion(0.2f);
}

void Player::travel(float xInput, float zInput)
{
	double oldX = x;
	double oldY = y;
	double oldZ = z;
	if (abilities.flying)
	{
		// 1.0: flight ignores gravity and keeps 60% of the vertical speed
		double oldYd = yd;
		float oldFlyingSpeed = flyingSpeed;
		flyingSpeed = 0.05f;
		Mob::travel(xInput, zInput);
		yd = oldYd * 0.6;
		flyingSpeed = oldFlyingSpeed;
	}
	else
	{
		Mob::travel(xInput, zInput);
	}

	double dx = x - oldX;
	double dy = y - oldY;
	double dz = z - oldZ;
	if (riding != nullptr)
		return;

	if (isUnderLiquid(Material::water))
	{
		int_t distance = static_cast<int_t>(std::round(Mth::sqrt(dx * dx + dy * dy + dz * dz) * 100.0f));
		if (distance > 0)
		{
			addStat(*StatList::distanceDoveStat, distance);
			addExhaustion(0.015f * static_cast<float>(distance) * 0.01f);
		}
	}
	else if (isInWater())
	{
		int_t distance = static_cast<int_t>(std::round(Mth::sqrt(dx * dx + dz * dz) * 100.0f));
		if (distance > 0)
		{
			addStat(*StatList::distanceSwumStat, distance);
			addExhaustion(0.015f * static_cast<float>(distance) * 0.01f);
		}
	}
	else if (onLadder())
	{
		if (dy > 0.0)
			addStat(*StatList::distanceClimbedStat, static_cast<int_t>(std::round(dy * 100.0)));
	}
	else if (onGround)
	{
		int_t distance = static_cast<int_t>(std::round(Mth::sqrt(dx * dx + dz * dz) * 100.0f));
		if (distance > 0)
		{
			addStat(*StatList::distanceWalkedStat, distance);
			addExhaustion(0.01f * static_cast<float>(distance) * 0.01f);
		}
	}
	else
	{
		int_t distance = static_cast<int_t>(std::round(Mth::sqrt(dx * dx + dz * dz) * 100.0f));
		if (distance > 25)
			addStat(*StatList::distanceFlownStat, distance);
	}
}

void Player::causeFallDamage(float distance)
{
	if (abilities.mayfly)
		return;
	if (distance >= 2.0f)
		addStat(*StatList::distanceFallenStat,
			static_cast<int_t>(std::round(static_cast<double>(distance) * 100.0)));
	Mob::causeFallDamage(distance);
}

void Player::outOfWorld()
{
	takingOutOfWorldDamage = true;
	Mob::outOfWorld();
	takingOutOfWorldDamage = false;
}

int_t Player::decreaseAirSupply(int_t air)
{
	// 1.0 updateBreathUnderwater: respiration skips some ticks of air loss
	int_t bonus = EnchantmentHelper::getOxygenBonus(inventory);
	return bonus > 0 && random.nextInt(bonus + 1) > 0 ? air : Mob::decreaseAirSupply(air);
}
