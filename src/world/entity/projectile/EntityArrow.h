#pragma once

#include <memory>

#include "world/entity/Entity.h"

class Mob;
class Player;

class EntityArrow : public Entity
{
protected:
	int_t xTile = -1;
	int_t yTile = -1;
	int_t zTile = -1;
	int_t inTile = 0;
	int_t inData = 0;
	bool inGround = false;
	int_t ticksInGround = 0;
	int_t ticksInAir = 0;

public:
	bool doesArrowBelongToPlayer = false;
	int_t arrowShake = 0;
	bool critArrow = false;
	std::weak_ptr<Entity> owner;

	EntityArrow(Level &level);
	EntityArrow(Level &level, double x, double y, double z);
	EntityArrow(Level &level, Mob &owner);
	// b1.8 bow: power 0..2 from how long the string was drawn
	EntityArrow(Level &level, Mob &owner, float power);
	// 1.5.2 ArrowEntity(world, shooter, target, speed, divergence): a mob shooting at a mob
	EntityArrow(Level &level, Mob &owner, Mob &target, float speed, float divergence);
	double damage = 2.0;
	int_t punchLevel = 0;

	jstring getEncodeId() const override { return u"Arrow"; }
	void setArrowHeading(double xd, double yd, double zd, float speed, float spread);
	void setVelocity(double xd, double yd, double zd);
	void lerpMotion(double xd, double yd, double zd) override { setVelocity(xd, yd, zd); }
	void tick() override;
	void playerTouch(Player &player) override;

protected:
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
};
