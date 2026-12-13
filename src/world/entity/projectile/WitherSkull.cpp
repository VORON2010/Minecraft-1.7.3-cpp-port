#include "world/entity/projectile/WitherSkull.h"

#include <algorithm>

#include "world/entity/Mob.h"
#include "world/entity/effect/MobEffect.h"
#include "world/level/Level.h"
#include "world/level/Explosion.h"
#include "world/level/tile/EndPortalFrameTile.h"
#include "world/level/tile/EndPortalTile.h"
#include "world/item/Item.h"
#include "world/level/tile/Tile.h"
#include "world/phys/HitResult.h"

WitherSkull::WitherSkull(Level &level) : EntityFireball(level)
{
	dataWatcher.addObject(10, static_cast<byte_t>(0));
	setSize(0.3125f, 0.3125f);
}

WitherSkull::WitherSkull(Level &level, Mob &owner, double xPower, double yPower, double zPower)
	: EntityFireball(level, owner, xPower, yPower, zPower)
{
	dataWatcher.addObject(10, static_cast<byte_t>(0));
	setSize(0.3125f, 0.3125f);
}

bool WitherSkull::isDangerous() const
{
	return dataWatcher.getWatchableObjectByte(10) == 1;
}

void WitherSkull::setDangerous(bool charged)
{
	dataWatcher.updateObject(10, static_cast<byte_t>(charged ? 1 : 0));
}

float WitherSkull::getInertia() const
{
	return isDangerous() ? 0.73f : EntityFireball::getInertia();
}

float WitherSkull::getTileExplosionResistance(Tile &tile, float resistance)
{
	if (isDangerous() && &tile != &Tile::bedrock && tile.id != Tile::endPortal.id && tile.id != Tile::endPortalFrame.id)
		resistance = std::min(0.8f, resistance);
	return resistance;
}

void WitherSkull::onHit(HitResult &hit)
{
	if (level.isOnline)
		return;
	if (hit.entity != nullptr)
	{
		std::shared_ptr<Entity> shooter = owner.lock();
		Mob *shooterMob = dynamic_cast<Mob *>(shooter.get());
		if (shooterMob != nullptr)
		{
			if (hit.entity->hurt(shooterMob, 8) && !hit.entity->isAlive())
				shooterMob->heal(5);
		}
		else if (Mob *mob = dynamic_cast<Mob *>(hit.entity.get()))
			mob->hurtByMagic(nullptr, 5);
		else
			hit.entity->hurt(nullptr, 5);
		if (Mob *mob = dynamic_cast<Mob *>(hit.entity.get()))
		{
			int_t seconds = 0;
			if (level.difficulty == 2)
				seconds = 10;
			else if (level.difficulty == 3)
				seconds = 40;
			if (seconds > 0)
				mob->addEffect(MobEffectInstance(MobEffect::wither.id, 20 * seconds, 1));
		}
	}
	level.createExplosion(this, x, y, z, 1.0f, false);
	remove();
}
