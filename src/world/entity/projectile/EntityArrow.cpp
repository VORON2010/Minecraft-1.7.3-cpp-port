#include "world/entity/projectile/EntityArrow.h"

#include <cmath>

#include "world/entity/Mob.h"
#include "world/entity/monster/Enderman.h"
#include "world/entity/player/Player.h"
#include "world/item/Items.h"
#include "world/item/Item.h"
#include "world/level/Level.h"
#include "world/level/tile/Tile.h"
#include "world/phys/AABB.h"
#include "world/phys/HitResult.h"
#include "world/phys/Vec3.h"
#include "util/Mth.h"

EntityArrow::EntityArrow(Level &level) : Entity(level)
{
	setSize(0.5f, 0.5f);
}

EntityArrow::EntityArrow(Level &level, double x, double y, double z) : EntityArrow(level)
{
	setPos(x, y, z);
	heightOffset = 0.0f;
}

EntityArrow::EntityArrow(Level &level, Mob &owner) : EntityArrow(level, owner, 1.0f)
{
}

EntityArrow::EntityArrow(Level &level, Mob &owner, float power) : EntityArrow(level)
{
	this->owner = level.getEntityRef(owner);
	doesArrowBelongToPlayer = owner.isPlayer();
	absMoveTo(owner.x, owner.y + owner.getHeadHeight(), owner.z, owner.yRot, owner.xRot);
	x -= Mth::cos(yRot * Mth::DEGRAD) * 0.16f;
	y -= 0.1f;
	z -= Mth::sin(yRot * Mth::DEGRAD) * 0.16f;
	setPos(x, y, z);
	heightOffset = 0.0f;
	xd = -Mth::sin(yRot * Mth::DEGRAD) * Mth::cos(xRot * Mth::DEGRAD);
	zd = Mth::cos(yRot * Mth::DEGRAD) * Mth::cos(xRot * Mth::DEGRAD);
	yd = -Mth::sin(xRot * Mth::DEGRAD);
	setArrowHeading(xd, yd, zd, power * 1.5f, 1.0f);
}

EntityArrow::EntityArrow(Level &level, Mob &owner, Mob &target, float speed, float divergence) : EntityArrow(level)
{
	this->owner = level.getEntityRef(owner);
	doesArrowBelongToPlayer = owner.isPlayer();
	y = owner.y + owner.getHeadHeight() - 0.1f;
	double dx = target.x - owner.x;
	double dy = target.bb.y0 + target.bbHeight / 3.0f - y;
	double dz = target.z - owner.z;
	double flat = Mth::sqrt(dx * dx + dz * dz);
	if (flat < 1.0E-7)
		return;
	float yaw = static_cast<float>(std::atan2(dz, dx) * 180.0 / Mth::PI) - 90.0f;
	float pitch = static_cast<float>(-(std::atan2(dy, flat) * 180.0 / Mth::PI));
	moveTo(owner.x + dx / flat, y, owner.z + dz / flat, yaw, pitch);
	heightOffset = 0.0f;
	float lift = static_cast<float>(flat) * 0.2f;
	setArrowHeading(dx, dy + lift, dz, speed, divergence);
}

void EntityArrow::setArrowHeading(double xd, double yd, double zd, float speed, float spread)
{
	float distance = Mth::sqrt(xd * xd + yd * yd + zd * zd);
	xd /= distance;
	yd /= distance;
	zd /= distance;
	xd += random.nextGaussian() * 0.0075f * spread;
	yd += random.nextGaussian() * 0.0075f * spread;
	zd += random.nextGaussian() * 0.0075f * spread;
	this->xd = xd * speed;
	this->yd = yd * speed;
	this->zd = zd * speed;
	float horizontal = Mth::sqrt(this->xd * this->xd + this->zd * this->zd);
	yRotO = yRot = static_cast<float>(std::atan2(this->xd, this->zd) * 180.0 / Mth::PI);
	xRotO = xRot = static_cast<float>(std::atan2(this->yd, horizontal) * 180.0 / Mth::PI);
	ticksInGround = 0;
}

void EntityArrow::setVelocity(double xd, double yd, double zd)
{
	this->xd = xd;
	this->yd = yd;
	this->zd = zd;
	if (xRotO == 0.0f && yRotO == 0.0f)
	{
		float horizontal = Mth::sqrt(xd * xd + zd * zd);
		yRotO = yRot = static_cast<float>(std::atan2(xd, zd) * 180.0 / Mth::PI);
		xRotO = xRot = static_cast<float>(std::atan2(yd, horizontal) * 180.0 / Mth::PI);
		absMoveTo(x, y, z, yRot, xRot);
		ticksInGround = 0;
	}
}

void EntityArrow::tick()
{
	Entity::tick();
	if (xRotO == 0.0f && yRotO == 0.0f)
	{
		float horizontal = Mth::sqrt(xd * xd + zd * zd);
		yRotO = yRot = static_cast<float>(std::atan2(xd, zd) * 180.0 / Mth::PI);
		xRotO = xRot = static_cast<float>(std::atan2(yd, horizontal) * 180.0 / Mth::PI);
	}

	int_t tileId = level.getTile(xTile, yTile, zTile);
	if (tileId > 0)
	{
		Tile *tile = Tile::tiles[tileId];
		if (tile != nullptr)
		{
			AABB *aabb = tile->getAABB(level, xTile, yTile, zTile);
			if (aabb != nullptr && aabb->contains(*Vec3::newTemp(x, y, z)))
				inGround = true;
		}
	}

	if (arrowShake > 0)
		arrowShake--;

	if (inGround)
	{
		tileId = level.getTile(xTile, yTile, zTile);
		int_t data = level.getData(xTile, yTile, zTile);
		if (tileId == inTile && data == inData)
		{
			ticksInGround++;
			if (ticksInGround == 1200)
				remove();
		}
		else
		{
			inGround = false;
			xd *= random.nextFloat() * 0.2f;
			yd *= random.nextFloat() * 0.2f;
			zd *= random.nextFloat() * 0.2f;
			ticksInGround = 0;
			ticksInAir = 0;
		}
		return;
	}

	ticksInAir++;
	Vec3 *from = Vec3::newTemp(x, y, z);
	Vec3 *to = Vec3::newTemp(x + xd, y + yd, z + zd);
	HitResult hit = level.clip(*from, *to, false);
	Vec3 *collisionEnd = to;
	if (hit.type != HitResult::Type::NONE && hit.pos != nullptr)
		collisionEnd = Vec3::newTemp(hit.pos->x, hit.pos->y, hit.pos->z);

	std::shared_ptr<Entity> hitEntity;
	double bestDistance = 0.0;
	std::shared_ptr<Entity> ownerRef = owner.lock();
	AABB *searchBox = bb.expand(xd, yd, zd)->grow(1.0, 1.0, 1.0);
	const auto &entities = level.getEntities(this, *searchBox);
	for (const auto &entity : entities)
	{
		if (!entity->isPickable())
			continue;
		if (ownerRef != nullptr && entity.get() == ownerRef.get() && ticksInAir < 5)
			continue;
		AABB *entityBox = entity->bb.grow(0.3f, 0.3f, 0.3f);
		HitResult entityHit = entityBox->clip(*from, *collisionEnd);
		if (entityHit.type == HitResult::Type::NONE || entityHit.pos == nullptr)
			continue;
		double distance = from->distanceTo(*entityHit.pos);
		if (distance < bestDistance || bestDistance == 0.0)
		{
			hitEntity = entity;
			bestDistance = distance;
		}
	}
	if (hitEntity != nullptr)
		hit = HitResult(hitEntity);

	if (hit.type != HitResult::Type::NONE)
	{
		if (hit.type == HitResult::Type::ENTITY && hit.entity != nullptr)
		{
			Entity *damageSource = ownerRef.get();
			float speed = Mth::sqrt(xd * xd + yd * yd + zd * zd);
			int_t hitDamage = static_cast<int_t>(std::ceil(static_cast<double>(speed) * damage));
			if (critArrow)
				hitDamage += random.nextInt(hitDamage / 2 + 2);
			// 1.5.2: a burning arrow sets what it hits on fire (not endermen)
			if (onFire > 0 && dynamic_cast<Enderman *>(hit.entity.get()) == nullptr)
				hit.entity->setOnFire(5);
			Entity::damageProjectile = this;
			bool damaged = hit.entity->hurt(damageSource != nullptr ? damageSource : this, hitDamage);
			if (damaged && punchLevel > 0 && dynamic_cast<Mob *>(hit.entity.get()) != nullptr)
			{
				float flat = Mth::sqrt(xd * xd + zd * zd);
				if (flat > 0.0f)
					hit.entity->push(xd * punchLevel * 0.6f / flat, 0.1, zd * punchLevel * 0.6f / flat);
			}
			// 1.5.2: the shooter hears a ding when an arrow hits another player
			if (damaged && dynamic_cast<Player *>(hit.entity.get()) != nullptr && dynamic_cast<Player *>(ownerRef.get()) != nullptr && hit.entity != ownerRef)
				level.playSoundEffect(ownerRef->x, ownerRef->y + ownerRef->getHeadHeight(), ownerRef->z, u"random.successful_hit", 0.18f, 0.45f);
			Entity::damageProjectile = nullptr;
			if (damaged)
			{
				level.playSoundAtEntity(*this, u"random.bowhit", 1.0f, 1.2f / (random.nextFloat() * 0.2f + 0.9f));
				remove();
			}
			else
			{
				xd *= -0.1f;
				yd *= -0.1f;
				zd *= -0.1f;
				yRot += 180.0f;
				yRotO += 180.0f;
				ticksInAir = 0;
			}
		}
		else if (hit.pos != nullptr)
		{
			xTile = hit.x;
			yTile = hit.y;
			zTile = hit.z;
			inTile = level.getTile(xTile, yTile, zTile);
			inData = level.getData(xTile, yTile, zTile);
			xd = hit.pos->x - x;
			yd = hit.pos->y - y;
			zd = hit.pos->z - z;
			float impactDistance = Mth::sqrt(xd * xd + yd * yd + zd * zd);
			x -= xd / impactDistance * 0.05f;
			y -= yd / impactDistance * 0.05f;
			z -= zd / impactDistance * 0.05f;
			level.playSoundAtEntity(*this, u"random.bowhit", 1.0f, 1.2f / (random.nextFloat() * 0.2f + 0.9f));
			inGround = true;
			arrowShake = 7;
			critArrow = false;
		}
	}

	if (critArrow)
	{
		for (int_t i = 0; i < 4; ++i)
			level.addParticle(u"crit", x + xd * i / 4.0, y + yd * i / 4.0, z + zd * i / 4.0, -xd, -yd + 0.2, -zd);
	}

	x += xd;
	y += yd;
	z += zd;
	float horizontal = Mth::sqrt(xd * xd + zd * zd);
	yRot = static_cast<float>(std::atan2(xd, zd) * 180.0 / Mth::PI);
	xRot = static_cast<float>(std::atan2(yd, horizontal) * 180.0 / Mth::PI);
	while (xRot - xRotO < -180.0f) xRotO -= 360.0f;
	while (xRot - xRotO >= 180.0f) xRotO += 360.0f;
	while (yRot - yRotO < -180.0f) yRotO -= 360.0f;
	while (yRot - yRotO >= 180.0f) yRotO += 360.0f;
	xRot = xRotO + (xRot - xRotO) * 0.2f;
	yRot = yRotO + (yRot - yRotO) * 0.2f;
	float drag = 0.99f;
	float gravity = 0.03f;
	if (isInWater())
	{
		for (int_t i = 0; i < 4; ++i)
		{
			float bubbleOffset = 0.25f;
			level.addParticle(u"bubble", x - xd * bubbleOffset, y - yd * bubbleOffset, z - zd * bubbleOffset, xd, yd, zd);
		}
		drag = 0.8f;
	}
	xd *= drag;
	yd *= drag;
	zd *= drag;
	yd -= gravity;
	setPos(x, y, z);

	// 1.5.2 ArrowEntity.tick ends with checkBlockCollisions, so a flying arrow presses a wooden button
	int_t x0 = Mth::floor(bb.x0 + 0.001);
	int_t y0 = Mth::floor(bb.y0 + 0.001);
	int_t z0 = Mth::floor(bb.z0 + 0.001);
	int_t x1 = Mth::floor(bb.x1 - 0.001);
	int_t y1 = Mth::floor(bb.y1 - 0.001);
	int_t z1 = Mth::floor(bb.z1 - 0.001);
	if (level.hasChunksAt(x0, y0, z0, x1, y1, z1))
		for (int_t tx = x0; tx <= x1; ++tx)
			for (int_t ty = y0; ty <= y1; ++ty)
				for (int_t tz = z0; tz <= z1; ++tz)
				{
					int_t tile = level.getTile(tx, ty, tz);
					if (tile > 0)
						Tile::tiles[tile]->entityInside(level, tx, ty, tz, *this);
				}
}

void EntityArrow::playerTouch(Player &player)
{
	if (!level.isOnline && inGround && doesArrowBelongToPlayer && arrowShake <= 0)
	{
		ItemInstance stack(Items::arrow->getShiftedIndex(), 1, 0);
		if (player.inventory.add(stack))
		{
			level.playSoundAtEntity(*this, u"random.pop", 0.2f, ((random.nextFloat() - random.nextFloat()) * 0.7f + 1.0f) * 2.0f);
			player.take(*this, 1);
			remove();
		}
	}
}

void EntityArrow::addAdditionalSaveData(CompoundTag &tag)
{
	tag.putShort(u"xTile", static_cast<short_t>(xTile));
	tag.putShort(u"yTile", static_cast<short_t>(yTile));
	tag.putShort(u"zTile", static_cast<short_t>(zTile));
	tag.putByte(u"inTile", static_cast<byte_t>(inTile));
	tag.putByte(u"inData", static_cast<byte_t>(inData));
	tag.putByte(u"shake", static_cast<byte_t>(arrowShake));
	tag.putByte(u"inGround", static_cast<byte_t>(inGround ? 1 : 0));
	tag.putDouble(u"damage", damage);
	tag.putBoolean(u"player", doesArrowBelongToPlayer);
}

void EntityArrow::readAdditionalSaveData(CompoundTag &tag)
{
	xTile = tag.getShort(u"xTile");
	yTile = tag.getShort(u"yTile");
	zTile = tag.getShort(u"zTile");
	inTile = tag.getByte(u"inTile") & 255;
	inData = tag.getByte(u"inData") & 255;
	arrowShake = tag.getByte(u"shake") & 255;
	inGround = tag.getByte(u"inGround") == 1;
	if (tag.contains(u"damage"))
		damage = tag.getDouble(u"damage");
	doesArrowBelongToPlayer = tag.getBoolean(u"player");
}
