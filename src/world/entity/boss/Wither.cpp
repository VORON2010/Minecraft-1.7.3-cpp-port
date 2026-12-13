#include "world/entity/boss/Wither.h"

#include <algorithm>
#include <cmath>

#include "nbt/CompoundTag.h"
#include "util/Mth.h"
#include "world/entity/ai/AnimalGoals.h"
#include "world/entity/ai/Goals.h"
#include "world/entity/ai/PathNavigation.h"
#include "world/entity/player/Player.h"
#include "world/entity/projectile/EntityArrow.h"
#include "world/entity/projectile/WitherSkull.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/level/Level.h"
#include "world/level/Explosion.h"
#include "world/level/tile/EndPortalFrameTile.h"
#include "world/level/tile/EndPortalTile.h"
#include "world/item/Item.h"
#include "world/level/tile/Tile.h"
#include "world/phys/AABB.h"

namespace
{
	// 1.5.2 WitherEntity UNDEAD_FILTER: any living thing that is not undead
	bool livingNotUndead(Entity &entity)
	{
		Mob *mob = dynamic_cast<Mob *>(&entity);
		return mob != nullptr && !mob->isUndead();
	}

	double nextDouble(Random &random, double lo, double hi)
	{
		return lo >= hi ? lo : random.nextDouble() * (hi - lo) + lo;
	}
}

Wither::Wither(Level &level) : Monster(level)
{
	dataWatcher.addObject(16, static_cast<int_t>(100));
	dataWatcher.addObject(17, static_cast<int_t>(0));
	dataWatcher.addObject(18, static_cast<int_t>(0));
	dataWatcher.addObject(19, static_cast<int_t>(0));
	dataWatcher.addObject(20, static_cast<int_t>(0));
	health = getMaxHealth();
	textureName = u"/mob/wither.png";
	setSize(0.9f, 4.0f);
	fireImmune = true;
	const float walkSpeed = 0.6f;
	getNavigation().setCanFloat(true);
	goalSelector->addGoal(0, std::make_unique<FloatGoal>(*this));
	goalSelector->addGoal(2, std::make_unique<RangedAttackGoal>(*this, *this, walkSpeed, 40, 40, 20.0f));
	goalSelector->addGoal(5, std::make_unique<RandomStrollGoal>(*this, walkSpeed));
	goalSelector->addGoal(6, std::make_unique<LookAtPlayerGoal>(*this, [](Entity &) { return true; }, true, 8.0f));
	goalSelector->addGoal(7, std::make_unique<RandomLookAroundGoal>(*this));
	targetSelector->addGoal(1, std::make_unique<HurtByTargetGoal>(*this, false));
	targetSelector->addGoal(2, std::make_unique<NearestAttackableTargetGoal>(*this, livingNotUndead, false, 30.0f, 0, false, false));
	xpReward = 50;
}

jstring Wither::getTexture()
{
	int_t ticks = getInvulnerableTicks();
	return ticks > 0 && (ticks > 80 || ticks / 5 % 2 != 1) ? u"/mob/wither_invul.png" : u"/mob/wither.png";
}

int_t Wither::getInvulnerableTicks() const { return dataWatcher.getWatchableObjectInt(20); }
void Wither::setInvulnerableTicks(int_t ticks) { dataWatcher.updateObject(20, ticks); }
int_t Wither::getSynchedHealth() const { return dataWatcher.getWatchableObjectInt(16); }
bool Wither::isPowered() const { return getSynchedHealth() <= 300 / 2; }

void Wither::setHeadTarget(int_t head, const std::shared_ptr<Mob> &target)
{
	headTargets[head] = target;
	dataWatcher.updateObject(17 + head, target != nullptr ? target->entityId : 0);
}

void Wither::onSummoned()
{
	setInvulnerableTicks(220);
	health = getMaxHealth() / 3;
}

void Wither::aiStep()
{
	if (!level.isOnline)
		dataWatcher.updateObject(16, health);
	yd *= 0.6f;
	std::shared_ptr<Mob> main = getHeadTarget(0);
	if (!level.isOnline && main != nullptr)
	{
		if (y < main->y || (!isPowered() && y < main->y + 5.0))
		{
			if (yd < 0.0)
				yd = 0.0;
			yd += (0.5 - yd) * 0.6f;
		}
		double dx = main->x - x;
		double dz = main->z - z;
		double distSqr = dx * dx + dz * dz;
		if (distSqr > 9.0)
		{
			double dist = Mth::sqrt(distSqr);
			xd += (dx / dist * 0.5 - xd) * 0.6f;
			zd += (dz / dist * 0.5 - zd) * 0.6f;
		}
	}
	if (xd * xd + zd * zd > 0.05f)
		yRot = static_cast<float>(std::atan2(zd, xd)) * (180.0f / Mth::PI) - 90.0f;
	Monster::aiStep();

	for (int_t i = 0; i < 2; ++i)
	{
		yRotOHeads[i] = yRotHeads[i];
		xRotOHeads[i] = xRotHeads[i];
	}
	for (int_t i = 0; i < 2; ++i)
	{
		std::shared_ptr<Mob> target = getHeadTarget(i + 1);
		if (target != nullptr)
		{
			double hx = getHeadX(i + 1);
			double hy = getHeadY(i + 1);
			double hz = getHeadZ(i + 1);
			double dx = target->x - hx;
			double dy = target->y + target->getHeadHeight() - hy;
			double dz = target->z - hz;
			double flat = Mth::sqrt(dx * dx + dz * dz);
			float yaw = static_cast<float>(std::atan2(dz, dx) * 180.0 / Mth::PI) - 90.0f;
			float pitch = static_cast<float>(-(std::atan2(dy, flat) * 180.0 / Mth::PI));
			xRotHeads[i] = rotlerp(xRotHeads[i], pitch, 40.0f);
			yRotHeads[i] = rotlerp(yRotHeads[i], yaw, 10.0f);
		}
		else
			yRotHeads[i] = rotlerp(yRotHeads[i], yBodyRot, 10.0f);
	}

	bool powered = isPowered();
	for (int_t i = 0; i < 3; ++i)
	{
		double hx = getHeadX(i);
		double hy = getHeadY(i);
		double hz = getHeadZ(i);
		level.addParticle(u"smoke", hx + random.nextGaussian() * 0.3f, hy + random.nextGaussian() * 0.3f, hz + random.nextGaussian() * 0.3f, 0.0, 0.0, 0.0);
		if (powered && level.random.nextInt(4) == 0)
			level.addParticle(u"mobSpell", hx + random.nextGaussian() * 0.3f, hy + random.nextGaussian() * 0.3f, hz + random.nextGaussian() * 0.3f, 0.7f, 0.7f, 0.5);
	}
	if (getInvulnerableTicks() > 0)
	{
		for (int_t i = 0; i < 3; ++i)
			level.addParticle(u"mobSpell", x + random.nextGaussian(), y + random.nextFloat() * 3.3f, z + random.nextGaussian(), 0.7f, 0.7f, 0.9f);
	}
}

void Wither::serverAiStep()
{
	if (getInvulnerableTicks() > 0)
	{
		int_t ticks = getInvulnerableTicks() - 1;
		if (ticks <= 0)
		{
			level.createExplosion(this, x, y + getHeadHeight(), z, 7.0f, false);
			level.levelEvent(nullptr, 1013, static_cast<int_t>(x), static_cast<int_t>(y), static_cast<int_t>(z), 0);
		}
		setInvulnerableTicks(ticks);
		if (tickCount % 10 == 0)
			heal(10);
		return;
	}

	Monster::serverAiStep();
	for (int_t head = 1; head < 3; ++head)
	{
		if (tickCount < nextHeadUpdate[head - 1])
			continue;
		nextHeadUpdate[head - 1] = tickCount + 10 + random.nextInt(10);
		if (level.difficulty >= 2 && idleHeadUpdates[head - 1]++ > 15)
		{
			float hr = 10.0f;
			float vr = 5.0f;
			double tx = nextDouble(random, x - hr, x + hr);
			double ty = nextDouble(random, y - vr, y + vr);
			double tz = nextDouble(random, z - hr, z + hr);
			performRangedAttack(head + 1, tx, ty, tz, true);
			idleHeadUpdates[head - 1] = 0;
		}
		std::shared_ptr<Mob> target = getHeadTarget(head);
		if (target != nullptr)
		{
			if (target->isAlive() && distanceToSqr(*target) <= 900.0 && canSee(*target))
			{
				performRangedAttack(head + 1, *target);
				nextHeadUpdate[head - 1] = tickCount + 40 + random.nextInt(20);
				idleHeadUpdates[head - 1] = 0;
			}
			else
				setHeadTarget(head, nullptr);
		}
		else
		{
			AABB *area = bb.grow(20.0, 8.0, 20.0);
			std::vector<std::shared_ptr<Entity>> candidates = level.getEntitiesOfCondition(livingNotUndead, *area);
			for (int_t tries = 0; tries < 10 && !candidates.empty(); ++tries)
			{
				size_t pick = static_cast<size_t>(random.nextInt(static_cast<int_t>(candidates.size())));
				std::shared_ptr<Mob> mob = std::dynamic_pointer_cast<Mob>(candidates[pick]);
				if (mob != nullptr && mob.get() != this && mob->isAlive() && canSee(*mob))
				{
					if (Player *player = dynamic_cast<Player *>(mob.get()))
					{
						if (!player->abilities.invulnerable)
							setHeadTarget(head, mob);
					}
					else
						setHeadTarget(head, mob);
					break;
				}
				candidates.erase(candidates.begin() + static_cast<std::ptrdiff_t>(pick));
			}
		}
	}

	setHeadTarget(0, getAttackTarget());

	if (destroyBlocksTick > 0)
	{
		destroyBlocksTick--;
		if (destroyBlocksTick == 0)
		{
			int_t by = Mth::floor(y);
			int_t bx = Mth::floor(x);
			int_t bz = Mth::floor(z);
			bool destroyed = false;
			for (int_t ox = -1; ox <= 1; ++ox)
				for (int_t oz = -1; oz <= 1; ++oz)
					for (int_t oy = 0; oy <= 3; ++oy)
					{
						int_t tx = bx + ox;
						int_t ty = by + oy;
						int_t tz = bz + oz;
						int_t id = level.getTile(tx, ty, tz);
						if (id > 0 && id != Tile::bedrock.id && id != Tile::endPortal.id && id != Tile::endPortalFrame.id)
						{
							int_t data = level.getData(tx, ty, tz);
							level.levelEvent(2001, tx, ty, tz, id + (data << 12));
							if (Tile::tiles[id] != nullptr)
								Tile::tiles[id]->spawnResources(level, tx, ty, tz, data);
							destroyed = level.setTile(tx, ty, tz, 0) || destroyed;
						}
					}
			if (destroyed)
				level.levelEvent(nullptr, 1012, static_cast<int_t>(x), static_cast<int_t>(y), static_cast<int_t>(z), 0);
		}
	}
	if (tickCount % 20 == 0)
		heal(1);
}

double Wither::getHeadX(int_t head) const
{
	if (head <= 0)
		return x;
	float angle = (yBodyRot + static_cast<float>(180 * (head - 1))) / 180.0f * Mth::PI;
	return x + Mth::cos(angle) * 1.3;
}

double Wither::getHeadY(int_t head) const
{
	return head <= 0 ? y + 3.0 : y + 2.2;
}

double Wither::getHeadZ(int_t head) const
{
	if (head <= 0)
		return z;
	float angle = (yBodyRot + static_cast<float>(180 * (head - 1))) / 180.0f * Mth::PI;
	return z + Mth::sin(angle) * 1.3;
}

float Wither::rotlerp(float from, float to, float max) const
{
	float diff = Mth::wrapDegrees(to - from);
	if (diff > max)
		diff = max;
	if (diff < -max)
		diff = -max;
	return from + diff;
}

void Wither::performRangedAttack(int_t head, Mob &target)
{
	performRangedAttack(head, target.x, target.y + target.getHeadHeight() * 0.5, target.z, head == 0 && random.nextFloat() < 0.001f);
}

void Wither::performRangedAttack(int_t head, double tx, double ty, double tz, bool dangerous)
{
	level.levelEvent(nullptr, 1014, static_cast<int_t>(x), static_cast<int_t>(y), static_cast<int_t>(z), 0);
	double hx = getHeadX(head);
	double hy = getHeadY(head);
	double hz = getHeadZ(head);
	auto skull = std::make_shared<WitherSkull>(level, *this, tx - hx, ty - hy, tz - hz);
	if (dangerous)
		skull->setDangerous(true);
	skull->y = hy;
	skull->x = hx;
	skull->z = hz;
	level.addEntity(skull);
}

void Wither::performRangedAttack(Mob &target, float power)
{
	(void)power;
	performRangedAttack(0, target);
}

bool Wither::hurt(Entity *source, int_t dmg)
{
	if (getInvulnerableTicks() > 0)
		return false;
	if (isPowered() && dynamic_cast<EntityArrow *>(Entity::damageProjectile) != nullptr)
		return false;
	Mob *attacker = dynamic_cast<Mob *>(source);
	if (attacker != nullptr && dynamic_cast<Player *>(attacker) == nullptr && attacker->isUndead())
		return false;
	if (destroyBlocksTick <= 0)
		destroyBlocksTick = 20;
	for (int_t &idle : idleHeadUpdates)
		idle += 3;
	return Monster::hurt(source, dmg);
}

void Wither::dropDeathLoot()
{
	spawnAtLocation(ItemInstance(Items::netherStar->getShiftedIndex(), 1, 0), 0.0f);
}

void Wither::addAdditionalSaveData(CompoundTag &tag)
{
	Monster::addAdditionalSaveData(tag);
	tag.putInt(u"Invul", getInvulnerableTicks());
}

void Wither::readAdditionalSaveData(CompoundTag &tag)
{
	Monster::readAdditionalSaveData(tag);
	setInvulnerableTicks(tag.getInt(u"Invul"));
	dataWatcher.updateObject(16, health);
}
