#include "world/entity/item/HangingEntity.h"

#include <algorithm>

#include "nbt/CompoundTag.h"
#include "util/Mth.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"
#include "world/level/material/Material.h"

const int_t HangingEntity::OFFSET_X[4] = {0, -1, 0, 1};
const int_t HangingEntity::OFFSET_Z[4] = {1, 0, -1, 0};
const int_t HangingEntity::OPPOSITE[4] = {2, 3, 0, 1};
const int_t HangingEntity::FROM_FACING[6] = {-1, -1, 2, 0, 1, 3};

HangingEntity::HangingEntity(Level &level) : Entity(level)
{
	heightOffset = 0.0f;
	setSize(0.5f, 0.5f);
}

HangingEntity::HangingEntity(Level &level, int_t x, int_t y, int_t z, int_t dir) : HangingEntity(level)
{
	(void)dir;
	blockX = x;
	blockY = y;
	blockZ = z;
}

void HangingEntity::setDirection(int_t direction)
{
	dir = direction;
	yRotO = yRot = static_cast<float>(direction * 90);
	float halfX = static_cast<float>(getWidth());
	float halfY = static_cast<float>(getHeight());
	float halfZ = static_cast<float>(getWidth());
	if (direction != 2 && direction != 0)
		halfX = 0.5f;
	else
	{
		halfZ = 0.5f;
		yRot = yRotO = static_cast<float>(OPPOSITE[direction] * 90);
	}
	halfX /= 32.0f;
	halfY /= 32.0f;
	halfZ /= 32.0f;
	float px = blockX + 0.5f;
	float py = blockY + 0.5f;
	float pz = blockZ + 0.5f;
	const float wallOffset = 0.5625f;
	if (direction == 2) pz -= wallOffset;
	if (direction == 1) px -= wallOffset;
	if (direction == 0) pz += wallOffset;
	if (direction == 3) px += wallOffset;
	if (direction == 2) px -= getPositionOffset(getWidth());
	if (direction == 1) pz += getPositionOffset(getWidth());
	if (direction == 0) px += getPositionOffset(getWidth());
	if (direction == 3) pz -= getPositionOffset(getWidth());
	py += getPositionOffset(getHeight());
	setPos(px, py, pz);
	const float margin = -0.03125f;
	bb.set(px - halfX - margin, py - halfY - margin, pz - halfZ - margin, px + halfX + margin, py + halfY + margin, pz + halfZ + margin);
}

float HangingEntity::getPositionOffset(int_t length) const
{
	if (length == 32)
		return 0.5f;
	return length == 64 ? 0.5f : 0.0f;
}

void HangingEntity::tick()
{
	if (ticksSinceValidation++ == 100 && !level.isOnline)
	{
		ticksSinceValidation = 0;
		if (!removed && !canSurvive())
		{
			remove();
			onAttack();
		}
	}
}

bool HangingEntity::canSurvive()
{
	if (!level.getCubes(*this, bb).empty())
		return false;
	int_t width = std::max<int_t>(1, getWidth() / 16);
	int_t height = std::max<int_t>(1, getHeight() / 16);
	int_t tileX = blockX;
	int_t tileZ = blockZ;
	if (dir == 2)
		tileX = Mth::floor(x - getWidth() / 32.0f);
	if (dir == 1)
		tileZ = Mth::floor(z - getWidth() / 32.0f);
	if (dir == 0)
		tileX = Mth::floor(x - getWidth() / 32.0f);
	if (dir == 3)
		tileZ = Mth::floor(z - getWidth() / 32.0f);
	int_t tileY = Mth::floor(y - getHeight() / 32.0f);
	for (int_t i = 0; i < width; ++i)
		for (int_t j = 0; j < height; ++j)
		{
			const Material &material = dir != 2 && dir != 0
				? level.getMaterial(blockX, tileY + j, tileZ + i)
				: level.getMaterial(tileX + i, tileY + j, blockZ);
			if (!material.isSolid())
				return false;
		}
	for (const auto &entity : level.getEntities(this, bb))
		if (dynamic_cast<HangingEntity *>(entity.get()) != nullptr)
			return false;
	return true;
}

bool HangingEntity::hurt(Entity *source, int_t dmg)
{
	(void)dmg;
	if (!removed && !level.isOnline)
	{
		remove();
		markHurt();
		Player *player = dynamic_cast<Player *>(source);
		if (player != nullptr && player->abilities.instabuild)
			return true;
		onAttack();
	}
	return true;
}

void HangingEntity::move(double xd, double yd, double zd)
{
	if (!level.isOnline && !removed && xd * xd + yd * yd + zd * zd > 0.0)
	{
		remove();
		onAttack();
	}
}

void HangingEntity::push(double xd, double yd, double zd)
{
	if (!level.isOnline && !removed && xd * xd + yd * yd + zd * zd > 0.0)
	{
		remove();
		onAttack();
	}
}

void HangingEntity::addAdditionalSaveData(CompoundTag &tag)
{
	tag.putByte(u"Direction", static_cast<byte_t>(dir));
	tag.putInt(u"TileX", blockX);
	tag.putInt(u"TileY", blockY);
	tag.putInt(u"TileZ", blockZ);
	static const byte_t oldDir[4] = {2, 1, 0, 3};
	tag.putByte(u"Dir", oldDir[dir & 3]);
}

void HangingEntity::readAdditionalSaveData(CompoundTag &tag)
{
	if (tag.contains(u"Direction"))
		dir = tag.getByte(u"Direction");
	else
	{
		static const int_t fromOld[4] = {2, 1, 0, 3};
		dir = fromOld[tag.getByte(u"Dir") & 3];
	}
	blockX = tag.getInt(u"TileX");
	blockY = tag.getInt(u"TileY");
	blockZ = tag.getInt(u"TileZ");
	setDirection(dir);
}
