#pragma once

#include "world/entity/Entity.h"

// 1.5.2 DecorationEntity: something hung on a wall, dir 0 south, 1 west, 2 north, 3 east
class HangingEntity : public Entity
{
private:
	int_t ticksSinceValidation = 0;

	float getPositionOffset(int_t length) const;

public:
	// Direction.OFFSET_X / OFFSET_Z / OPPOSITE / FROM_FACING
	static const int_t OFFSET_X[4];
	static const int_t OFFSET_Z[4];
	static const int_t OPPOSITE[4];
	static const int_t FROM_FACING[6];

	int_t dir = 0;
	int_t blockX = 0;
	int_t blockY = 0;
	int_t blockZ = 0;

	explicit HangingEntity(Level &level);
	HangingEntity(Level &level, int_t x, int_t y, int_t z, int_t dir);

	void setDirection(int_t dir);
	void tick() override;
	virtual bool canSurvive();
	bool isPickable() override { return true; }
	bool hurt(Entity *source, int_t dmg) override;
	void move(double xd, double yd, double zd) override;
	void push(double xd, double yd, double zd) override;

	virtual int_t getWidth() const = 0;
	virtual int_t getHeight() const = 0;
	virtual void onAttack() = 0;

protected:
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
};
