#include "world/entity/ambient/Bat.h"

#include <cmath>
#include <ctime>

#include "nbt/CompoundTag.h"
#include "util/Mth.h"
#include "world/entity/player/Player.h"
#include "world/level/Level.h"

namespace
{
	double signum(double v) { return v > 0.0 ? 1.0 : (v < 0.0 ? -1.0 : 0.0); }
}

Bat::Bat(Level &level) : Mob(level)
{
	dataWatcher.addObject(16, static_cast<byte_t>(0));
	textureName = u"/mob/bat.png";
	setSize(0.5f, 0.9f);
	health = getMaxHealth();
	makeStepSound = false;
	setResting(true);
}

bool Bat::isResting() const
{
	return (dataWatcher.getWatchableObjectByte(16) & 1) != 0;
}

void Bat::setResting(bool resting)
{
	byte_t flags = dataWatcher.getWatchableObjectByte(16);
	dataWatcher.updateObject(16, static_cast<byte_t>(resting ? (flags | 1) : (flags & ~1)));
}

jstring Bat::getAmbientSound()
{
	return isResting() && random.nextInt(4) != 0 ? jstring() : jstring(u"mob.bat.idle");
}

void Bat::tick()
{
	Mob::tick();
	if (isResting())
	{
		xd = yd = zd = 0.0;
		y = Mth::floor(y) + 1.0 - bbHeight;
	}
	else
		yd *= 0.6f;
}

void Bat::serverAiMobStep()
{
	if (isResting())
	{
		if (!level.isBlockNormalCube(Mth::floor(x), static_cast<int_t>(y) + 1, Mth::floor(z)))
		{
			setResting(false);
			level.levelEvent(nullptr, 1015, static_cast<int_t>(x), static_cast<int_t>(y), static_cast<int_t>(z), 0);
		}
		else
		{
			if (random.nextInt(200) == 0)
				yHeadRot = static_cast<float>(random.nextInt(360));
			if (level.getNearestPlayer(*this, 4.0) != nullptr)
			{
				setResting(false);
				level.levelEvent(nullptr, 1015, static_cast<int_t>(x), static_cast<int_t>(y), static_cast<int_t>(z), 0);
			}
		}
		return;
	}

	if (hasTarget && (!level.isEmptyTile(targetX, targetY, targetZ) || targetY < 1))
		hasTarget = false;
	if (!hasTarget || random.nextInt(30) == 0)
		hasTarget = false;
	if (hasTarget)
	{
		double dx = targetX - static_cast<int_t>(x);
		double dy = targetY - static_cast<int_t>(y);
		double dz = targetZ - static_cast<int_t>(z);
		if (static_cast<float>(dx * dx + dy * dy + dz * dz) < 4.0f)
			hasTarget = false;
	}
	if (!hasTarget)
	{
		targetX = static_cast<int_t>(x) + random.nextInt(7) - random.nextInt(7);
		targetY = static_cast<int_t>(y) + random.nextInt(6) - 2;
		targetZ = static_cast<int_t>(z) + random.nextInt(7) - random.nextInt(7);
		hasTarget = true;
	}
	double dx = targetX + 0.5 - x;
	double dy = targetY + 0.1 - y;
	double dz = targetZ + 0.5 - z;
	xd += (signum(dx) * 0.5 - xd) * 0.1f;
	yd += (signum(dy) * 0.7f - yd) * 0.1f;
	zd += (signum(dz) * 0.5 - zd) * 0.1f;
	float wanted = static_cast<float>(std::atan2(zd, xd) * 180.0 / Mth::PI) - 90.0f;
	float turn = Mth::wrapDegrees(wanted - yRot);
	yya = 0.5f;
	yRot += turn;
	if (random.nextInt(100) == 0 && level.isBlockNormalCube(Mth::floor(x), static_cast<int_t>(y) + 1, Mth::floor(z)))
		setResting(true);
}

bool Bat::hurt(Entity *source, int_t dmg)
{
	if (!level.isOnline && isResting())
		setResting(false);
	return Mob::hurt(source, dmg);
}

bool Bat::canSpawn()
{
	int_t yy = Mth::floor(bb.y0);
	if (yy >= 63)
		return false;
	int_t brightness = level.getRawBrightness(Mth::floor(x), yy, Mth::floor(z));
	int_t limit = 4;
	// 1.5.2: around Halloween (20 October to 3 November) bats are not halved and like more light
	std::time_t now = std::time(nullptr);
	std::tm *date = std::localtime(&now);
	int_t month = date != nullptr ? date->tm_mon + 1 : 1;
	int_t day = date != nullptr ? date->tm_mday : 1;
	if ((month != 10 || day < 20) && (month != 11 || day > 3))
	{
		if (random.nextBoolean())
			return false;
	}
	else
		limit = 7;
	return brightness > random.nextInt(limit) ? false : Mob::canSpawn();
}

void Bat::addAdditionalSaveData(CompoundTag &tag)
{
	Mob::addAdditionalSaveData(tag);
	tag.putByte(u"BatFlags", static_cast<byte_t>(dataWatcher.getWatchableObjectByte(16)));
}

void Bat::readAdditionalSaveData(CompoundTag &tag)
{
	Mob::readAdditionalSaveData(tag);
	dataWatcher.updateObject(16, static_cast<byte_t>(tag.getByte(u"BatFlags")));
}
