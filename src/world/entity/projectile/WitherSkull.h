#pragma once

#include "world/entity/projectile/EntityFireball.h"

// 1.5.2 WitherSkullEntity: a small explosive skull; the blue (charged) one is slow and cuts through stone
class WitherSkull : public EntityFireball
{
public:
	explicit WitherSkull(Level &level);
	WitherSkull(Level &level, Mob &owner, double xPower, double yPower, double zPower);
	jstring getEncodeId() const override { return u"WitherSkull"; }
	bool isPickable() override { return false; }
	bool hurt(Entity *source, int_t dmg) override { (void)source; (void)dmg; return false; }
	bool isDangerous() const;
	void setDangerous(bool charged);
	float getTileExplosionResistance(Tile &tile, float resistance) override;

protected:
	float getInertia() const override;
	bool burns() const override { return false; }
	void onHit(HitResult &hit) override;
};
